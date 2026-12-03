#include <gtest/gtest.h>

#include <cstdlib>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/damage.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/dev_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/systems/dev_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::TileCoord TargetTile{4, 2};
constexpr world::FactionId Rival{2};

struct Fixture {
    core::Registry registry;
    event::EventBus bus;
    world::EntityFactory factory = world::make_entity_factory();
    world::Terrain terrain{7}; // dry land around TargetTile
    world::DevSystem system{registry, bus, factory, terrain};
    core::EntityId target = spawn_target();

    core::EntityId spawn_target() {
        const core::EntityId id = *factory.spawn(registry, "character", "Player");
        registry.get<world::Position>(id)->point = world::centre_of(TargetTile);
        world::set_owner(registry, id, world::PlayerFaction);
        return id;
    }

    core::EntityId site(world::FactionId faction, world::TileCoord tile) {
        const core::EntityId id = *factory.spawn(registry, world::BuildingArchetype, "Building");
        world::make_building(registry, id, *world::find_construction(world::BuildingType::Mine), tile);
        world::set_owner(registry, id, faction);
        return id;
    }

    std::vector<core::EntityId> soldiers() {
        std::vector<core::EntityId> ids;
        registry.each<world::Soldier>([&](core::EntityId id, world::Soldier&) { ids.push_back(id); });
        return ids;
    }

    std::vector<core::EntityId> vehicles() {
        std::vector<core::EntityId> ids;
        registry.each<world::Vehicle>([&](core::EntityId id, world::Vehicle&) { ids.push_back(id); });
        return ids;
    }
};

} // namespace

TEST(DevSystem, ItemsRequestedGoIntoTheTargetsInventory) {
    // Given
    Fixture world;
    const int before = world.registry.get<world::SolidInventory>(world.target)->count(world::items::Steel);

    // When
    world.bus.publish(world::DevItemsRequested{world.target, world::ItemType::Steel, 100});

    // Then
    EXPECT_EQ(world.registry.get<world::SolidInventory>(world.target)->count(world::items::Steel),
              before + 100);
}

TEST(DevSystem, SpawnedSoldierStandsArmedOnAFreeTileBesideTheTargetForItsFaction) {
    // Given
    Fixture world;

    // When
    world.bus.publish(world::DevSpawnRequested{world::SoldierArchetype, "Soldier", Rival, world.target});

    // Then
    const std::vector<core::EntityId> soldiers = world.soldiers();
    ASSERT_EQ(soldiers.size(), 1u);
    const core::EntityId soldier = soldiers.front();
    EXPECT_EQ(world::owner_of(world.registry, soldier), Rival);
    const world::TileCoord tile =
        world::tile_containing(world.registry.get<world::Position>(soldier)->point);
    EXPECT_FALSE(tile == TargetTile);
    EXPECT_LE(std::abs(tile.x - TargetTile.x), 1);
    EXPECT_LE(std::abs(tile.y - TargetTile.y), 1);
    const auto& inventory = *world.registry.get<world::SolidInventory>(soldier);
    EXPECT_EQ(inventory.count(world::items::Weapon), 1);
    EXPECT_EQ(inventory.count(world::items::Ammo), world::items::Ammo.max_stack);
}

TEST(DevSystem, CrewedVehicleComesWithAnArmedSoldierOfItsFactionInsideAndAmmo) {
    // Given
    Fixture world;

    // When
    world.bus.publish(
        world::DevSpawnRequested{world::BattleTankArchetype, "Battle Tank", Rival, world.target, true});

    // Then
    const std::vector<core::EntityId> vehicles = world.vehicles();
    ASSERT_EQ(vehicles.size(), 1u);
    const core::EntityId tank = vehicles.front();
    EXPECT_EQ(world::owner_of(world.registry, tank), Rival);
    EXPECT_TRUE(world::is_crewed(world.registry, tank));
    const std::vector<core::EntityId> soldiers = world.soldiers();
    ASSERT_EQ(soldiers.size(), 1u);
    EXPECT_EQ(world::owner_of(world.registry, soldiers.front()), Rival);
    EXPECT_GT(world.registry.get<world::SolidInventory>(tank)->count(world::items::Ammo), 0);
}

TEST(DevSystem, UncrewedVehicleComesEmpty) {
    // Given
    Fixture world;

    // When
    world.bus.publish(world::DevSpawnRequested{world::BattleTankArchetype, "Battle Tank", world::PlayerFaction,
                                               world.target, false});

    // Then
    ASSERT_EQ(world.vehicles().size(), 1u);
    EXPECT_FALSE(world::is_crewed(world.registry, world.vehicles().front()));
    EXPECT_TRUE(world.soldiers().empty());
}

TEST(DevSystem, UnknownArchetypeSpawnsNothing) {
    // Given
    Fixture world;
    const std::size_t before = world.registry.entities().size();

    // When
    world.bus.publish(world::DevSpawnRequested{"dragon", "Dragon", Rival, world.target});

    // Then
    EXPECT_EQ(world.registry.entities().size(), before);
}

TEST(DevSystem, HealRestoresFullHealth) {
    // Given
    Fixture world;
    world::apply_damage(world.registry, world.target, 60);

    // When
    world.bus.publish(world::DevHealRequested{world.target});

    // Then
    EXPECT_EQ(world.registry.get<world::Health>(world.target)->current, world::MaxHealth);
}

TEST(DevSystem, HealReturnsAVehicleToItsOwnMaximum) {
    // Given
    Fixture world;
    const core::EntityId tank = *world.factory.spawn(world.registry, world::BattleTankArchetype, "Battle Tank");
    const int max = world.registry.get<world::Health>(tank)->max;
    world::apply_damage(world.registry, tank, 60);

    // When
    world.bus.publish(world::DevHealRequested{tank});

    // Then
    EXPECT_EQ(world.registry.get<world::Health>(tank)->current, max);
}

TEST(DevSystem, GodModeTargetTakesNoDamage) {
    // Given
    Fixture world;
    world.bus.publish(world::DevGodModeRequested{world.target, true});

    // When
    world::apply_damage(world.registry, world.target, 1000);

    // Then
    ASSERT_NE(world.registry.find(world.target), nullptr);
    EXPECT_EQ(world.registry.get<world::Health>(world.target)->current, world::MaxHealth);
}

TEST(DevSystem, GodModeTurnedOffLetsDamageThroughAgain) {
    // Given
    Fixture world;
    world.bus.publish(world::DevGodModeRequested{world.target, true});
    world.bus.publish(world::DevGodModeRequested{world.target, false});

    // When
    world::apply_damage(world.registry, world.target, 30);

    // Then
    EXPECT_EQ(world.registry.get<world::Health>(world.target)->current, world::MaxHealth - 30);
}

TEST(DevSystem, FinishConstructionCompletesOnlyThatFactionsSites) {
    // Given
    Fixture world;
    const core::EntityId own = world.site(world::PlayerFaction, {10, 10});
    const core::EntityId rival = world.site(Rival, {20, 20});
    std::vector<core::EntityId> completed;
    auto subscription = event::subscribe_scoped<world::BuildingCompleted>(
        world.bus, [&](const world::BuildingCompleted& event) { completed.push_back(event.entity); });

    // When
    world.bus.publish(world::DevFinishConstructionRequested{world::PlayerFaction});

    // Then
    EXPECT_FALSE(world.registry.has<world::ConstructionSite>(own));
    EXPECT_TRUE(world.registry.has<world::ConstructionSite>(rival));
    EXPECT_EQ(completed, std::vector<core::EntityId>{own});
}

TEST(DevSystem, RivalFactionIsTheFirstAiFactionThatIsNotOurs) {
    // Given
    Fixture world;
    const core::EntityId ours = *world.factory.spawn(world.registry, world::AiCommanderArchetype, "AI");
    world::set_owner(world.registry, ours, world::PlayerFaction);
    const core::EntityId theirs = *world.factory.spawn(world.registry, world::AiCommanderArchetype, "AI");
    world::set_owner(world.registry, theirs, world::FactionId{3});

    // When
    const world::FactionId rival = world::rival_faction(world.registry, world::PlayerFaction);

    // Then
    EXPECT_EQ(rival, world::FactionId{3});
}

TEST(DevSystem, RivalFactionWithoutAiIsTheEnemyAlreadySpawned) {
    // Given
    Fixture world;
    const world::FactionId first = world::rival_faction(world.registry, world::PlayerFaction);
    const core::EntityId enemy = *world.factory.spawn(world.registry, world::SoldierArchetype, "Soldier");
    world::set_owner(world.registry, enemy, first);

    // When
    const world::FactionId second = world::rival_faction(world.registry, world::PlayerFaction);

    // Then
    EXPECT_EQ(second, first);
}

TEST(DevSystem, RivalFactionWithoutAiIsAFactionNobodyPlays) {
    // Given
    Fixture world;

    // When
    const world::FactionId rival = world::rival_faction(world.registry, world::PlayerFaction);

    // Then
    EXPECT_NE(rival, world::PlayerFaction);
    EXPECT_NE(rival, world::NoFaction);
}

TEST(DevSystem, AiPersonalityRequestSetsThatFactionsCommanderClampedToTheUnitRange) {
    // Given
    Fixture world;
    const core::EntityId ai = *world.factory.spawn(world.registry, world::AiCommanderArchetype, "AI");
    world::set_owner(world.registry, ai, world::FactionId{3});
    const core::EntityId other = *world.factory.spawn(world.registry, world::AiCommanderArchetype, "AI");
    world::set_owner(world.registry, other, world::FactionId{4});

    // When
    world.bus.publish(world::DevAiPersonalityRequested{world::FactionId{3}, 1.7f, -0.3f});

    // Then
    EXPECT_FLOAT_EQ(world.registry.get<world::AiCommander>(ai)->aggressiveness, 1.0f);
    EXPECT_FLOAT_EQ(world.registry.get<world::AiCommander>(ai)->conservativeness, 0.0f);
    EXPECT_FLOAT_EQ(world.registry.get<world::AiCommander>(other)->aggressiveness, 0.5f);
}
