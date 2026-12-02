#include <gtest/gtest.h>

#include <algorithm>

#include <memory>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/route_follower.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

using world::TileCoord;

// Everything here stays inside the spawn clearing, which is always grass.
struct Fixture {
    core::Registry registry;
    world::Terrain terrain{7};
    world::RouteNetwork network{std::make_unique<world::HeadquartersRoutePlanner>()};

    core::EntityId add(world::BuildingType type, TileCoord tile) {
        const core::EntityId id = registry.create("building");
        registry.add(id, world::Building{type, tile});
        return id;
    }
};

} // namespace

TEST(RouteNetwork, HeadquartersGetsOneRouteToEveryOtherBuilding) {
    // Given
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto mine_a = f.add(world::BuildingType::Mine, {5, 0});
    const auto mine_b = f.add(world::BuildingType::Mine, {0, -6});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_EQ(f.network.routes().size(), 2u);
    const world::Route* to_a = f.network.find({hq, mine_a});
    const world::Route* to_b = f.network.find({hq, mine_b});
    ASSERT_NE(to_a, nullptr);
    ASSERT_NE(to_b, nullptr);
    EXPECT_EQ(to_a->tiles.front(), (TileCoord{0, 0}));
    EXPECT_EQ(to_a->tiles.back(), (TileCoord{5, 0}));
    EXPECT_EQ(to_b->tiles.back(), (TileCoord{0, -6}));
}

TEST(RouteNetwork, EachHeadquartersGetsRoutesOnlyToTheBuildingsOfItsFaction) {
    // Given: two bases, each a headquarters and a mine
    Fixture f;
    constexpr world::FactionId Rival{2};
    const auto player_hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto player_mine = f.add(world::BuildingType::Mine, {5, 0});
    const auto rival_hq = f.add(world::BuildingType::Headquarters, {0, 8});
    const auto rival_mine = f.add(world::BuildingType::Mine, {5, 8});
    for (const auto id : {player_hq, player_mine}) {
        world::set_owner(f.registry, id, world::PlayerFaction);
    }
    for (const auto id : {rival_hq, rival_mine}) {
        world::set_owner(f.registry, id, Rival);
    }

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_EQ(f.network.routes().size(), 2u);
    EXPECT_NE(f.network.find({player_hq, player_mine}), nullptr);
    EXPECT_NE(f.network.find({rival_hq, rival_mine}), nullptr);
}

TEST(RouteNetwork, WithoutHeadquartersThereAreNoRoutes) {
    // Given
    Fixture f;
    f.add(world::BuildingType::Mine, {3, 0});
    f.add(world::BuildingType::Mine, {6, 0});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_TRUE(f.network.routes().empty());
}

TEST(RouteNetwork, RouteWalksAroundABuildingInTheWay) {
    // Given: a mine sits between the headquarters and the target
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    f.add(world::BuildingType::Mine, {2, 0});
    const auto target = f.add(world::BuildingType::Mine, {4, 0});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({hq, target});
    ASSERT_NE(route, nullptr);
    ASSERT_TRUE(route->reachable());
    for (const TileCoord tile : route->tiles) {
        EXPECT_FALSE(tile == (TileCoord{2, 0}));
    }
}

TEST(RouteNetwork, UnreachableBuildingKeepsAnEmptyRoute) {
    // Given: the target is walled in by eight other buildings
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto target = f.add(world::BuildingType::Mine, {6, 6});
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx != 0 || dy != 0) {
                f.add(world::BuildingType::Mine, {6 + dx, 6 + dy});
            }
        }
    }
    world::RouteNetwork network{std::make_unique<world::HeadquartersRoutePlanner>(), 500};

    // When
    network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = network.find({hq, target});
    ASSERT_NE(route, nullptr);
    EXPECT_FALSE(route->reachable());
}

TEST(RouteNetwork, EachRebuildBumpsTheRevision) {
    // Given
    Fixture f;
    f.add(world::BuildingType::Headquarters, {0, 0});
    f.network.rebuild(f.registry, f.terrain);
    const auto before = f.network.revision();

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_GT(f.network.revision(), before);
}

TEST(RouteNetwork, RoutesAvoidEveryTileOfAMultiTileBuildingInTheWay) {
    // Given: a 1x5 wall-like building between the headquarters and the target
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const core::EntityId wall = f.registry.create("wall");
    f.registry.add(wall, world::Building{world::BuildingType::Mine, {2, -2}, {1, 5}});
    const auto target = f.add(world::BuildingType::Mine, {4, 0});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({hq, target});
    ASSERT_NE(route, nullptr);
    ASSERT_TRUE(route->reachable());
    for (const TileCoord tile : route->tiles) {
        EXPECT_FALSE(tile.x == 2 && tile.y >= -2 && tile.y <= 2);
    }
}

TEST(RouteNetwork, ARouteLeavesAMultiTileBuildingFromAnyOfItsSides) {
    // Given: a 3x3 headquarters whose origin corner is walled in by other buildings
    Fixture f;
    const core::EntityId hq = f.registry.create("hq");
    f.registry.add(hq, world::Building{world::BuildingType::Headquarters, {0, 0}, {3, 3}});
    f.add(world::BuildingType::Mine, {-1, -1});
    f.add(world::BuildingType::Mine, {-1, 0});
    f.add(world::BuildingType::Mine, {0, -1});
    f.add(world::BuildingType::Mine, {1, -1});
    f.add(world::BuildingType::Mine, {-1, 1});
    const auto target = f.add(world::BuildingType::Mine, {6, 6});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({hq, target});
    ASSERT_NE(route, nullptr);
    EXPECT_TRUE(route->reachable());
}

TEST(RouteNetwork, AFinishedPipeKeepsNoWorkerRouteOnceNobodyWalksIt) {
    // Given
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto site = f.add(world::BuildingType::Pipe, {8, 0});
    f.registry.add(site, world::ConstructionSite{});
    const auto finished = f.add(world::BuildingType::Pipe, {8, 3});
    const auto walked = f.add(world::BuildingType::Pipe, {8, 6});
    const auto worker = f.registry.create("worker");
    f.registry.add(worker, world::RouteFollower{world::RouteKey{hq, walked}});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_NE(f.network.find({hq, site}), nullptr);
    EXPECT_EQ(f.network.find({hq, finished}), nullptr);
    EXPECT_NE(f.network.find({hq, walked}), nullptr);
}

TEST(RouteNetwork, ABuildingPlacedAwayFromEveryRouteOnlyAddsItsOwnSearch) {
    // Given: two routes computed
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    f.add(world::BuildingType::Mine, {5, 0});
    const auto south = f.add(world::BuildingType::Mine, {0, -6});
    f.network.rebuild(f.registry, f.terrain);
    const std::vector<TileCoord> before = f.network.find({hq, south})->tiles;

    // When: a third building, off both routes
    f.add(world::BuildingType::Mine, {-6, 6});
    f.network.rebuild(f.registry, f.terrain);

    // Then: only the new route was searched; the others are as they were
    EXPECT_EQ(f.network.routes().size(), 3u);
    EXPECT_EQ(f.network.searched(), 1u);
    EXPECT_EQ(f.network.find({hq, south})->tiles, before);
}

TEST(RouteNetwork, ARouteANewBuildingStandsOnIsSearchedAgainAroundIt) {
    // Given: a straight route east
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto target = f.add(world::BuildingType::Mine, {6, 0});
    f.network.rebuild(f.registry, f.terrain);
    const TileCoord middle = f.network.find({hq, target})->tiles[3];

    // When: a building on it
    f.add(world::BuildingType::Mine, middle);
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({hq, target});
    ASSERT_TRUE(route->reachable());
    EXPECT_EQ(std::count(route->tiles.begin(), route->tiles.end(), middle), 0);
}

TEST(RouteNetwork, AnUnreachableRouteIsSearchedAgainOnlyOnceABuildingIsGone) {
    // Given: a target walled in by eight buildings, its route unreachable
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto target = f.add(world::BuildingType::Mine, {6, 6});
    std::vector<core::EntityId> walls;
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx != 0 || dy != 0) {
                walls.push_back(f.add(world::BuildingType::Mine, {6 + dx, 6 + dy}));
            }
        }
    }
    world::RouteNetwork network{std::make_unique<world::HeadquartersRoutePlanner>(), 500};
    network.rebuild(f.registry, f.terrain);
    ASSERT_FALSE(network.find({hq, target})->reachable());

    // When: one more building elsewhere, then a wall comes down
    f.add(world::BuildingType::Mine, {-6, -6});
    network.rebuild(f.registry, f.terrain);
    const bool searched_after_adding = !network.find({hq, target})->reachable() && network.searched() == 1u;
    f.registry.destroy(walls[1]); // the wall on (5, 6), beside the target (a corner would not open it)
    network.rebuild(f.registry, f.terrain);

    // Then: adding left it alone (only the new building's route was searched); removing opened it
    EXPECT_TRUE(searched_after_adding);
    EXPECT_TRUE(network.find({hq, target})->reachable());
}
