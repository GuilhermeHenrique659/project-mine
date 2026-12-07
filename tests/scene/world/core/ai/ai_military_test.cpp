#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"

namespace {

constexpr world::FactionId Mine{2};
constexpr world::FactionId Other{3};

struct Field {
    core::Registry registry;
    world::EntityFactory factory = world::make_entity_factory();

    Field() { world::track_buildings(registry); }

    core::EntityId building(world::BuildingType type, world::TileCoord tile, world::FactionId faction,
                            bool finished = true) {
        const core::EntityId id = *factory.spawn(registry, world::BuildingArchetype, "Building");
        world::make_building(registry, id, *world::find_construction(type), tile);
        if (finished) {
            registry.remove<world::ConstructionSite>(id);
        }
        world::set_owner(registry, id, faction);
        return id;
    }

    core::EntityId soldier(world::FactionId faction, bool weapon, bool ammo) {
        const core::EntityId id = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
        world::set_owner(registry, id, faction);
        auto* carried = registry.get<world::SolidInventory>(id);
        if (weapon) {
            carried->add(world::items::Weapon, 1);
        }
        if (ammo) {
            carried->add(world::items::Ammo, 10);
        }
        return id;
    }
};

} // namespace

TEST(AiMilitary, OnlyArmedSoldiersOfTheFactionOutsideVehiclesAreCounted) {
    // Given: an armed soldier, one without ammo, one without a weapon, an enemy's, and a passenger
    Field field;
    const core::EntityId armed = field.soldier(Mine, true, true);
    field.soldier(Mine, true, false);
    field.soldier(Mine, false, true);
    field.soldier(Other, true, true);
    const core::EntityId seated = field.soldier(Mine, true, true);
    field.registry.add(seated, world::Passenger{});

    // When
    const auto soldiers = world::armed_soldiers(field.registry, Mine);

    // Then
    EXPECT_EQ(soldiers, std::vector<core::EntityId>{armed});
}

TEST(AiMilitary, TheAttackGroupIsEveryoneButTheHomeGuardOnceTheArmyIsBigEnough) {
    // Given: exactly the attack army size, and one soldier less
    std::vector<core::EntityId> ready;
    for (int i = 1; i <= world::AiAttackArmySize; ++i) {
        ready.push_back(static_cast<core::EntityId>(i));
    }
    std::vector<core::EntityId> short_of_one(ready.begin(), ready.end() - 1);

    // When
    const auto group = world::attack_group(ready, world::AiAttackArmySize, world::AiHomeGuard);
    const auto none = world::attack_group(short_of_one, world::AiAttackArmySize, world::AiHomeGuard);

    // Then: the lowest ids stay home
    ASSERT_EQ(group.size(), static_cast<std::size_t>(world::AiAttackArmySize - world::AiHomeGuard));
    EXPECT_EQ(group.front(), static_cast<core::EntityId>(world::AiHomeGuard + 1));
    EXPECT_TRUE(none.empty());
}

TEST(AiMilitary, TheTargetIsTheNearestFinishedClaimingBuildingOfAnotherFaction) {
    // Given: its own building and an unfinished enemy one nearer, a claimless enemy pipe, and
    // two finished enemy mines
    Field field;
    field.building(world::BuildingType::Mine, {10, 0}, Mine);
    field.building(world::BuildingType::Mine, {20, 0}, Other, false);
    field.building(world::BuildingType::Pipe, {30, 0}, Other);
    const core::EntityId far = field.building(world::BuildingType::Mine, {100, 0}, Other);
    const core::EntityId near = field.building(world::BuildingType::Mine, {60, 0}, Other);

    // When
    const core::EntityId first = world::nearest_target(field.registry, Mine, {0, 0});
    field.registry.destroy(near);
    const core::EntityId second = world::nearest_target(field.registry, Mine, {0, 0});
    field.registry.destroy(far);
    const core::EntityId none = world::nearest_target(field.registry, Mine, {0, 0});

    // Then
    EXPECT_EQ(first, near);
    EXPECT_EQ(second, far);
    EXPECT_EQ(none, 0u);
}

TEST(AiMilitary, ThePreferredTargetWinsWhileItStillStandsAndQualifies) {
    // Given: a nearer and a farther enemy mine
    Field field;
    const core::EntityId near = field.building(world::BuildingType::Mine, {60, 0}, Other);
    const core::EntityId far = field.building(world::BuildingType::Mine, {100, 0}, Other);

    // When
    const core::EntityId preferred = world::choose_target(field.registry, Mine, {0, 0}, far);
    field.registry.destroy(far);
    const core::EntityId gone = world::choose_target(field.registry, Mine, {0, 0}, far);

    // Then
    EXPECT_EQ(preferred, far);
    EXPECT_EQ(gone, near);
}

TEST(AiMilitary, TheBlockingBuildingIsTheOneWhoseTerritoryHoldsTheTile) {
    // Given: an enemy mine claiming 5 tiles around its middle
    Field field;
    const core::EntityId mine = field.building(world::BuildingType::Mine, {50, 50}, Other);

    // When / Then
    EXPECT_EQ(world::blocking_building(field.registry, Mine, {55, 55}), mine);
    EXPECT_EQ(world::blocking_building(field.registry, Mine, {80, 80}), 0u);
    EXPECT_EQ(world::blocking_building(field.registry, Other, {55, 55}), 0u);
}
