#include <gtest/gtest.h>

#include <optional>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/build_rules.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"

namespace {

constexpr world::TileCoord Grass{1, 1}; // inside the spawn clearing: always grass

world::Construction headquarters() {
    return *world::find_construction(world::BuildingType::Headquarters);
}

// A construction that needs a headquarters and costs 10 iron ore. Only one building type
// exists yet, so it borrows it; it is not unique and needs a headquarters (its rules).
world::Construction mine() {
    return {"Test Mine", "icon_test", world::BuildingType::Headquarters,
            {{world::items::IronOre, 10}}, 5.0f, {std::make_shared<world::NeedsHeadquartersRule>()}};
}

std::optional<world::TileCoord> find_water(const world::Terrain& terrain) {
    for (int x = 0; x < 400; ++x) {
        for (int y = 0; y < 400; ++y) {
            if (terrain.tile_at({x, y}) == world::TileType::Water) {
                return world::TileCoord{x, y};
            }
        }
    }
    return std::nullopt;
}

constexpr world::FactionId Rival{2};

void place(core::Registry& registry, world::BuildingType type, world::TileCoord tile,
           world::FactionId faction = world::NoFaction) {
    const core::EntityId id = registry.create("building");
    registry.add(id, world::Building{type, tile});
    world::set_owner(registry, id, faction);
}

} // namespace

TEST(BuildRules, TheFirstHeadquartersCanBeBuiltWithoutPaying) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);

    // When
    const auto result = world::can_build(registry, headquarters(), Grass, terrain, world::NoFaction, nullptr);

    // Then
    EXPECT_EQ(result, world::BuildResult::Ok);
}

TEST(BuildRules, ASecondHeadquartersIsRefused) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {5, 5});

    // When
    const auto result = world::can_build(registry, headquarters(), Grass, terrain, world::NoFaction, nullptr);

    // Then
    EXPECT_TRUE(world::has_headquarters(registry, world::NoFaction));
    EXPECT_EQ(result, world::BuildResult::AlreadyExists);
}

TEST(BuildRules, EachFactionMayBuildItsOwnHeadquarters) {
    // Given: the player's headquarters stands, away from Grass
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {40, 40}, world::PlayerFaction);

    // When
    const auto rival = world::can_build(registry, headquarters(), Grass, terrain, Rival, nullptr);
    const auto player = world::can_build(registry, headquarters(), Grass, terrain,
                                         world::PlayerFaction, nullptr);

    // Then
    EXPECT_EQ(rival, world::BuildResult::Ok);
    EXPECT_EQ(player, world::BuildResult::AlreadyExists);
}

TEST(BuildRules, AnotherFactionsHeadquartersDoesNotUnlockBuildings) {
    // Given
    core::Registry registry;
    place(registry, world::BuildingType::Headquarters, {5, 5}, world::PlayerFaction);

    // When
    const auto rival = world::check_unlocked(registry, mine(), Rival);
    const auto player = world::check_unlocked(registry, mine(), world::PlayerFaction);

    // Then
    EXPECT_EQ(rival, world::BuildResult::NeedsHeadquarters);
    EXPECT_EQ(player, world::BuildResult::Ok);
}

TEST(BuildRules, EntriesWithoutATypeCannotBeBuilt) {
    // Given
    core::Registry registry;
    place(registry, world::BuildingType::Headquarters, {5, 5});

    // When
    const auto result = world::check_unlocked(registry, world::Construction{"Storage", "icon"}, world::NoFaction);

    // Then
    EXPECT_EQ(result, world::BuildResult::NotBuildable);
}

TEST(BuildRules, OtherBuildingsNeedAHeadquartersFirst) {
    // Given
    core::Registry registry;

    // When
    const auto before = world::check_unlocked(registry, mine(), world::NoFaction);
    place(registry, world::BuildingType::Headquarters, {5, 5});
    const auto after = world::check_unlocked(registry, mine(), world::NoFaction);

    // Then
    EXPECT_EQ(before, world::BuildResult::NeedsHeadquarters);
    EXPECT_EQ(after, world::BuildResult::Ok);
}

TEST(BuildRules, WaterAndOccupiedTilesAreBlocked) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    const auto water = find_water(terrain);
    ASSERT_TRUE(water);
    place(registry, world::BuildingType::Headquarters, Grass);
    world::SolidInventory inventory(10);
    inventory.add(world::items::IronOre, 10);

    // When
    const auto on_water = world::can_build(registry, mine(), *water, terrain, world::NoFaction, &inventory);
    const auto on_building = world::can_build(registry, mine(), Grass, terrain, world::NoFaction, &inventory);

    // Then
    EXPECT_EQ(on_water, world::BuildResult::TileBlocked);
    EXPECT_EQ(on_building, world::BuildResult::TileBlocked);
}

TEST(BuildRules, TheCostMustBeInThePayersInventory) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {5, 5});
    world::SolidInventory inventory(10);
    inventory.add(world::items::IronOre, 9);

    // When
    const auto short_by_one = world::can_build(registry, mine(), Grass, terrain, world::NoFaction, &inventory);
    inventory.add(world::items::IronOre, 1);
    const auto enough = world::can_build(registry, mine(), Grass, terrain, world::NoFaction, &inventory);
    const auto no_payer = world::can_build(registry, mine(), Grass, terrain, world::NoFaction, nullptr);

    // Then
    EXPECT_EQ(short_by_one, world::BuildResult::NotEnoughResources);
    EXPECT_EQ(enough, world::BuildResult::Ok);
    EXPECT_EQ(no_payer, world::BuildResult::NotEnoughResources);
}

namespace {

world::Construction catalog_mine() { return *world::find_construction(world::BuildingType::Mine); }

// Whether no tile of a mine's footprint from `origin` is water.
bool dry_footprint(const world::Terrain& terrain, world::TileCoord origin) {
    const world::TileSize size = catalog_mine().size;
    for (int dy = 0; dy < size.height; ++dy) {
        for (int dx = 0; dx < size.width; ++dx) {
            if (terrain.tile_at({origin.x + dx, origin.y + dy}) == world::TileType::Water) {
                return false;
            }
        }
    }
    return true;
}

std::optional<world::TileCoord> find_ore(const world::Terrain& terrain) {
    for (int x = -60; x < 60; ++x) {
        for (int y = -60; y < 60; ++y) {
            const world::TileType type = terrain.tile_at({x, y});
            if (world::is_ore(type) && type != world::TileType::CrudeOil && dry_footprint(terrain, {x, y})) {
                return world::TileCoord{x, y};
            }
        }
    }
    return std::nullopt;
}

} // namespace

TEST(BuildRules, AMineCosts100IronOreAnd300Effort) {
    // Given / When
    const world::Construction mine = catalog_mine();

    // Then
    ASSERT_EQ(mine.cost.size(), 1u);
    EXPECT_EQ(mine.cost[0].item, world::items::IronOre);
    EXPECT_EQ(mine.cost[0].count, 100);
    EXPECT_FLOAT_EQ(mine.effort, 300.0f);
}

TEST(BuildRules, AMineMustStandOnAnOreTile) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {-40, -40});
    world::SolidInventory inventory(10);
    inventory.add(world::items::IronOre, 100);
    const auto ore = find_ore(terrain);
    ASSERT_TRUE(ore);

    // When
    const auto on_grass = world::can_build(registry, catalog_mine(), Grass, terrain, world::NoFaction, &inventory);
    const auto on_ore = world::can_build(registry, catalog_mine(), *ore, terrain, world::NoFaction, &inventory);

    // Then
    EXPECT_EQ(on_grass, world::BuildResult::NeedsOre);
    EXPECT_EQ(on_ore, world::BuildResult::Ok);
}

TEST(BuildRules, AMultiTileBuildingIsBlockedByABuildingUnderAnyOfItsTiles) {
    // Given
    core::Registry registry;
    world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {Grass.x + 1, Grass.y + 1});
    world::Construction big = headquarters();
    big.rules.clear();
    big.size = {2, 2};

    // When
    const auto overlapping = world::can_build(registry, big, Grass, terrain, world::NoFaction, nullptr);
    const auto beside = world::can_build(registry, big, {Grass.x - 2, Grass.y}, terrain, world::NoFaction, nullptr);

    // Then
    EXPECT_EQ(overlapping, world::BuildResult::TileBlocked);
    EXPECT_EQ(beside, world::BuildResult::Ok);
}

TEST(BuildRules, AMultiTileBuildingIsBlockedByWaterUnderAnyOfItsTiles) {
    // Given
    core::Registry registry;
    world::Terrain terrain(7);
    std::optional<world::TileCoord> origin;
    for (int x = 0; x < 400 && !origin; ++x) {
        for (int y = 0; y < 400 && !origin; ++y) {
            if (terrain.tile_at({x, y}) == world::TileType::Grass &&
                terrain.tile_at({x + 1, y + 1}) == world::TileType::Water) {
                origin = world::TileCoord{x, y};
            }
        }
    }
    ASSERT_TRUE(origin);
    world::Construction big = headquarters();
    big.rules.clear();
    big.size = {2, 2};

    // When: the origin is dry, the footprint's far corner is water
    const auto result = world::can_build(registry, big, *origin, terrain, world::NoFaction, nullptr);

    // Then
    EXPECT_EQ(result, world::BuildResult::TileBlocked);
}

namespace {

std::optional<world::TileCoord> find_tile(const world::Terrain& terrain, world::TileType type) {
    for (int x = -300; x < 300; ++x) {
        for (int y = -300; y < 300; ++y) {
            if (terrain.tile_at({x, y}) == type) {
                return world::TileCoord{x, y};
            }
        }
    }
    return std::nullopt;
}

world::SolidInventory rich_payer() {
    world::SolidInventory inventory(10);
    inventory.add(world::items::IronOre, 500);
    inventory.add(world::items::Steel, 500);
    return inventory;
}

} // namespace

TEST(BuildRules, AnOilPumpMustStandOnCrudeOilNotOnSolidOre) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {5, 5});
    world::SolidInventory payer = rich_payer();
    const auto oil = find_tile(terrain, world::TileType::CrudeOil);
    const auto iron = find_tile(terrain, world::TileType::IronOre);
    ASSERT_TRUE(oil && iron);
    const auto& pump = *world::find_construction(world::BuildingType::OilPump);

    // When
    const auto on_oil = world::can_build(registry, pump, *oil, terrain, world::NoFaction, &payer);
    const auto on_iron = world::can_build(registry, pump, *iron, terrain, world::NoFaction, &payer);
    const auto on_grass = world::can_build(registry, pump, Grass, terrain, world::NoFaction, &payer);

    // Then
    EXPECT_EQ(on_oil, world::BuildResult::Ok);
    EXPECT_EQ(on_iron, world::BuildResult::NeedsOre);
    EXPECT_EQ(on_grass, world::BuildResult::NeedsOre);
}

TEST(BuildRules, AMineCannotStandOnCrudeOil) {
    // Given
    core::Registry registry;
    const world::Terrain terrain(7);
    place(registry, world::BuildingType::Headquarters, {5, 5});
    world::SolidInventory payer = rich_payer();
    const auto oil = find_tile(terrain, world::TileType::CrudeOil);
    ASSERT_TRUE(oil);

    // When
    const auto result = world::can_build(
        registry, *world::find_construction(world::BuildingType::Mine), *oil, terrain, world::NoFaction, &payer);

    // Then
    EXPECT_EQ(result, world::BuildResult::NeedsOre);
}

TEST(BuildRules, AnotherFactionsTerritoryRefusesTheTile) {
    // Given: the rival claims the area around (1, 1); the player has a headquarters
    core::Registry registry;
    const world::Terrain terrain(7);
    world::track_buildings(registry);
    place(registry, world::BuildingType::Headquarters, {-40, -40}, world::PlayerFaction);
    const core::EntityId rival = registry.create("building");
    registry.add(rival, world::Building{world::BuildingType::Storage, {-3, -3}, {3, 3}});
    registry.add(rival, world::TerritoryClaim{6});
    world::set_owner(registry, rival, Rival);

    // When
    const auto result = world::can_place(registry, mine(), Grass, terrain, world::PlayerFaction);

    // Then
    EXPECT_EQ(result, world::BuildResult::EnemyTerritory);
}

TEST(BuildRules, OwnTerritoryAndFreeGroundAreFine) {
    // Given: the player claims the area around (1, 1)
    core::Registry registry;
    const world::Terrain terrain(7);
    world::track_buildings(registry);
    const core::EntityId own = registry.create("building");
    registry.add(own, world::Building{world::BuildingType::Headquarters, {-3, -3}, {3, 3}});
    registry.add(own, world::TerritoryClaim{6});
    world::set_owner(registry, own, world::PlayerFaction);

    // When
    const auto inside = world::can_place(registry, mine(), Grass, terrain, world::PlayerFaction);
    const auto outside = world::can_place(registry, mine(), {-30, -30}, terrain, world::PlayerFaction);

    // Then
    EXPECT_EQ(inside, world::BuildResult::Ok);
    EXPECT_NE(outside, world::BuildResult::EnemyTerritory);
}
