#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/soldier.hpp"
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
        stock().add(world::items::Steel, 200);
        stock().add(world::items::Electronics, 200);
        stock().add(world::items::Tool, 200);
        stock().add(world::items::Weapon, 5);
        stock().add(world::items::Ammo, 200);
    }

    // A soldier standing right beside the facility.
    core::EntityId soldier_beside() { return world::spawn_soldier(registry, "Soldier", {1.5f, 0.5f}); }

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
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {20.5f, 20.5f});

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
    const core::EntityId soldier = world::spawn_soldier(f.registry, "Soldier", {20.5f, 20.5f});
    f.registry.add(soldier, world::Passenger{99});

    // When
    f.bus.publish(world::UnitsAugmentRequested{{soldier}, f.facility});

    // Then
    EXPECT_FALSE(f.registry.has<world::AugmentOrder>(soldier));
    EXPECT_FALSE(f.registry.has<world::PathFollower>(soldier));
}
