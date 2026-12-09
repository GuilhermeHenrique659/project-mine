#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/augment_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

// A finished, powered Augmentation Facility on tile (2, 0) stocked for every augment; the
// spawn clearing around the origin is dry land.
struct Fixture {
    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{7};
    world::AugmentSystem system{registry, bus, terrain};
    core::EntityId facility = 0;

    Fixture() {
        world::track_buildings(registry);
        facility = registry.create("building");
        world::make_building(registry, facility,
                             *world::find_construction(world::BuildingType::AugmentationFacility), {2, 0});
        registry.remove<world::ConstructionSite>(facility);
        world::set_owner(registry, facility, world::PlayerFaction);
        stock().add(world::items::Steel, 200);
        stock().add(world::items::Electronics, 200);
        stock().add(world::items::Tool, 200);
        stock().add(world::items::Weapon, 5);
        stock().add(world::items::Ammo, 200);
    }

    // A soldier of the player standing right beside the facility.
    core::EntityId soldier_beside() { return player_soldier({1.5f, 0.5f}); }

    core::EntityId player_soldier(world::WorldPoint at) {
        const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", at);
        world::set_owner(registry, soldier, world::PlayerFaction);
        return soldier;
    }

    world::AugmentLevel level(core::EntityId soldier) const {
        return world::augment_level(*registry.get<world::PassiveSkills>(soldier));
    }

    world::SolidInventory& stock() { return *registry.get<world::SolidInventory>(facility); }
};

} // namespace

TEST(AugmentSystem, ASoldierBesideTheFacilityIsAugmentedAfterTenSecondsAndTheStockPays) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // When
    f.system.update(9.9f);
    const world::AugmentLevel before = f.level(soldier);
    f.system.update(0.2f);

    // Then: Dermal Plating first, for 30 steel and 10 tools
    EXPECT_EQ(before, world::AugmentLevel::Human);
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Augmented);
    EXPECT_TRUE(f.registry.get<world::PassiveSkills>(soldier)->has("Dermal Plating"));
    EXPECT_EQ(f.stock().count(world::items::Steel), 170);
    EXPECT_EQ(f.stock().count(world::items::Tool), 190);
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, AStockThatCannotPayInstallsNothingAndDropsTheOrder) {
    // Given: no tools left for the plating
    Fixture f;
    f.stock().remove(world::items::Tool, 200);
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // When
    f.system.update(10.1f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_EQ(f.stock().count(world::items::Steel), 200);
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, WithoutPowerTheInstallWaitsWithTheOrderKept) {
    // Given
    Fixture f;
    f.registry.get<world::PowerConsumer>(f.facility)->share = 0.0f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // When
    f.system.update(20.0f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_TRUE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, ASoldierFarAwayWalksToATileBesideTheFacility) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.player_soldier({20.5f, 20.5f});

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // Then: the path ends on the ring of tiles around the footprint (2..9, 0..7)
    const auto* path = f.registry.get<world::PathFollower>(soldier);
    ASSERT_NE(path, nullptr);
    ASSERT_FALSE(path->tiles.empty());
    const world::TileCoord end = path->tiles.back();
    EXPECT_TRUE(end.x >= 1 && end.x <= 10 && end.y >= -1 && end.y <= 8);
    EXPECT_TRUE(end.x == 1 || end.x == 10 || end.y == -1 || end.y == 8);
    EXPECT_TRUE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, AMoveOrderCancelsTheAugment) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});
    f.system.update(5.0f);

    // When
    f.bus.publish(world::UnitsMoveRequested{{soldier}, {1, 1}});
    f.system.update(6.0f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, AnAttackOrderCancelsTheAugment) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});
    f.system.update(5.0f);

    // When
    f.bus.publish(world::UnitsAttackRequested{{soldier}, 99});

    // Then
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
}

TEST(AugmentSystem, GoingToTheFacilityEndsTheSoldiersAttackAndResupply) {
    // Given: a shooting soldier would otherwise be held in place by its attack
    Fixture f;
    const core::EntityId soldier = f.player_soldier({20.5f, 20.5f});
    f.registry.add(soldier, world::AttackOrder{99, std::nullopt});
    f.registry.add(soldier, world::ResupplyOrder{98});

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // Then
    EXPECT_TRUE(f.registry.has<world::AugmentOrder>(soldier));
    EXPECT_FALSE(f.registry.has<world::AttackOrder>(soldier));
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(soldier));
}

TEST(AugmentSystem, RivalAndSyntheticSoldiersAreNotTakenIn) {
    // Given
    Fixture f;
    const core::EntityId rival = f.soldier_beside();
    world::set_owner(f.registry, rival, world::FactionId{2});
    const core::EntityId synthetic = f.soldier_beside();
    for (int i = 0; i <= static_cast<int>(world::LastAugment); ++i) {
        world::install_augment(f.registry, synthetic, static_cast<world::Augment>(i));
    }

    // When
    f.bus.publish(world::UnitsAugmentRequested{{rival, synthetic}, f.facility});

    // Then
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(rival));
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(synthetic));
}

TEST(AugmentSystem, ASecondVisitInstallsTheNextAugmentInOrder) {
    // Given: already plated
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    world::install_augment(f.registry, soldier, world::Augment::DermalPlating);

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});
    f.system.update(10.1f);

    // Then: Leg Actuators, for 20 steel and 20 electronics
    EXPECT_TRUE(f.registry.get<world::PassiveSkills>(soldier)->has("Leg Actuators"));
    EXPECT_EQ(f.stock().count(world::items::Steel), 180);
    EXPECT_EQ(f.stock().count(world::items::Electronics), 180);
}

TEST(AugmentSystem, ASoldierRidingInAVehicleIsNotTakenIn) {
    // Given: it cannot walk there on its own, so its order would never end
    Fixture f;
    const core::EntityId soldier = f.player_soldier({20.5f, 20.5f});
    f.registry.add(soldier, world::Passenger{99});

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // Then
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
    EXPECT_FALSE(f.registry.has<world::PathFollower>(soldier));
}

TEST(AugmentSystem, ASoldierSentToChooseWaitsBesideTheFacilityWithoutAnAugment) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});
    f.system.update(30.0f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_TRUE(f.registry.has<world::AugmentOrder>(soldier));
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), soldier);
}

TEST(AugmentSystem, TheChosenAugmentIsInstalledOutOfOrderAfterTenSeconds) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});
    f.system.update(1.0f);

    // When
    f.bus.publish(world::AugmentChoiceRequested{soldier, world::Augment::OcularImplant});
    f.system.update(9.9f);
    const bool early = f.registry.get<world::PassiveSkills>(soldier)->has("Ocular Implant");
    const core::EntityId installing = world::augmenting_unit(f.registry, world::PlayerFaction);
    f.system.update(0.2f);

    // Then: 30 electronics and 10 tools paid, and it stays there for the next choice
    EXPECT_FALSE(early);
    EXPECT_EQ(installing, soldier);
    EXPECT_TRUE(f.registry.get<world::PassiveSkills>(soldier)->has("Ocular Implant"));
    EXPECT_FALSE(f.registry.get<world::PassiveSkills>(soldier)->has("Dermal Plating"));
    EXPECT_EQ(f.stock().count(world::items::Electronics), 170);
    EXPECT_EQ(f.stock().count(world::items::Tool), 190);
    const auto* order = f.registry.get<world::AugmentOrder>(soldier);
    ASSERT_NE(order, nullptr);
    EXPECT_FALSE(order->augment.has_value());
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), soldier);
}

TEST(AugmentSystem, AChoiceAlreadyHeldOrNotAffordableIsIgnored) {
    // Given: plated, and no weapon in stock for the arm servos
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    world::install_augment(f.registry, soldier, world::Augment::DermalPlating);
    f.stock().remove(world::items::Weapon, 5);
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});

    // When
    f.bus.publish(world::AugmentChoiceRequested{soldier, world::Augment::DermalPlating});
    f.bus.publish(world::AugmentChoiceRequested{soldier, world::Augment::ArmServos});
    f.system.update(20.0f);

    // Then: still waiting for a choice it can have
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Augmented);
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), soldier);
}

TEST(AugmentSystem, ACancelSendsTheWaitingSoldierAway) {
    // Given
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});

    // When
    f.bus.publish(world::AugmentCancelRequested{soldier});

    // Then
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), 0u);
}

TEST(AugmentSystem, OnlyArrivedSoldiersOfTheFactionSentToChooseAreAugmenting) {
    // Given: one still walking, one sent by the AI way (no choice), one rival
    Fixture f;
    const core::EntityId walking = f.player_soldier({20.5f, 20.5f});
    const core::EntityId automatic = f.soldier_beside();
    const core::EntityId rival = f.soldier_beside();
    world::set_owner(f.registry, rival, world::FactionId{2});

    // When
    f.bus.publish(world::UnitsAugmentRequested{{walking}, f.facility, true});
    f.bus.publish(world::UnitsAugmentRequested{{automatic}, f.facility});

    // Then
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), 0u);
    EXPECT_EQ(world::augmenting_unit(f.registry, world::FactionId{2}), 0u);
}

TEST(AugmentSystem, CancellingDuringTheInstallPaysNothing) {
    // Given: 5 s into the install
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});
    f.bus.publish(world::AugmentChoiceRequested{soldier, world::Augment::LegActuators});
    f.system.update(5.0f);

    // When
    f.bus.publish(world::AugmentCancelRequested{soldier});
    f.system.update(6.0f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_EQ(f.stock().count(world::items::Steel), 200);
}

TEST(AugmentSystem, AChosenAugmentTheStockCannotPayAtTheEndLeavesTheSoldierWaiting) {
    // Given: the tools are taken away during the plating's install
    Fixture f;
    const core::EntityId soldier = f.soldier_beside();
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility, true});
    f.bus.publish(world::AugmentChoiceRequested{soldier, world::Augment::DermalPlating});
    f.system.update(5.0f);
    f.stock().remove(world::items::Tool, 200);

    // When
    f.system.update(6.0f);

    // Then
    EXPECT_EQ(f.level(soldier), world::AugmentLevel::Human);
    EXPECT_EQ(f.stock().count(world::items::Steel), 200);
    EXPECT_EQ(world::augmenting_unit(f.registry, world::PlayerFaction), soldier);
}
