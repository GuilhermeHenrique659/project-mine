#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/logistics_report.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

using world::TileCoord;

std::unique_ptr<world::RoutePlanner> hq_and_logistics() {
    std::vector<std::unique_ptr<world::RoutePlanner>> planners;
    planners.push_back(std::make_unique<world::HeadquartersRoutePlanner>());
    planners.push_back(std::make_unique<world::LogisticRoutePlanner>());
    planners.push_back(std::make_unique<world::LiquidLogisticRoutePlanner>());
    return std::make_unique<world::CompositeRoutePlanner>(std::move(planners));
}

// Everything here stays inside the spawn clearing, which is always grass.
struct Fixture {
    core::Registry registry;
    world::Terrain terrain{7};
    world::RouteNetwork network{hq_and_logistics()};

    core::EntityId add(world::BuildingType type, TileCoord tile) {
        const core::EntityId id = registry.create("building");
        registry.add(id, world::Building{type, tile});
        return id;
    }

    core::EntityId add_producer(TileCoord tile) {
        const core::EntityId id = add(world::BuildingType::Mine, tile);
        registry.add(id, world::Producer{});
        return id;
    }
};

} // namespace

TEST(LogisticRoutes, AStorageGetsNoRouteToAnotherFactionsProductionBuilding) {
    // Given
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    world::set_owner(f.registry, storage, world::PlayerFaction);
    const auto own = f.add_producer({5, 0});
    world::set_owner(f.registry, own, world::PlayerFaction);
    const auto rival = f.add_producer({0, -6});
    world::set_owner(f.registry, rival, world::FactionId{2});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_NE(f.network.find({storage, own}), nullptr);
    EXPECT_EQ(f.network.find({storage, rival}), nullptr);
}

TEST(LogisticsReport, ListsOnlyTheRoutesOfTheGivenFaction) {
    // Given: a storage and a mine for each faction
    Fixture f;
    constexpr world::FactionId Rival{2};
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto mine = f.add_producer({5, 0});
    for (const auto id : {storage, mine}) {
        world::set_owner(f.registry, id, world::PlayerFaction);
    }
    for (const auto id : {f.add(world::BuildingType::Storage, {0, 8}), f.add_producer({5, 8})}) {
        world::set_owner(f.registry, id, Rival);
    }
    f.network.rebuild(f.registry, f.terrain);

    // When
    const auto report = world::logistics_report(f.registry, f.network, world::PlayerFaction);

    // Then
    ASSERT_EQ(report.size(), 1u);
    EXPECT_EQ(report[0].key, (world::RouteKey{storage, mine}));
}

TEST(LogisticRoutes, EveryStorageGetsALogisticRouteToEveryProductionBuilding) {
    // Given
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto mine_a = f.add_producer({5, 0});
    const auto mine_b = f.add_producer({0, -6});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* to_a = f.network.find({storage, mine_a});
    const world::Route* to_b = f.network.find({storage, mine_b});
    ASSERT_NE(to_a, nullptr);
    ASSERT_NE(to_b, nullptr);
    EXPECT_EQ(to_a->kind, world::RouteKind::Logistic);
    EXPECT_EQ(to_b->kind, world::RouteKind::Logistic);
    EXPECT_EQ(to_a->tiles.back(), (TileCoord{5, 0}));
}

TEST(LogisticRoutes, StoragesGetALogisticRouteToFuelledGeneratorsButNotToSolarOnes) {
    // Given
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto coal = f.add(world::BuildingType::CoalGenerator, {5, 0});
    f.registry.add(coal, world::Generator{{world::GeneratorType::Coal,
                                           world::ItemStack{world::items::Coal, 1}, 1.0f,
                                           1000.0f}});
    const auto solar = f.add(world::BuildingType::Headquarters, {0, 6});
    f.registry.add(solar, world::Generator{});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    ASSERT_NE(f.network.find({storage, coal}), nullptr);
    EXPECT_EQ(f.network.find({storage, coal})->kind, world::RouteKind::Logistic);
    EXPECT_EQ(f.network.find({storage, solar}), nullptr);
}

TEST(LogisticRoutes, BuildingsThatDoNotProduceGetNoLogisticRoute) {
    // Given
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto other_storage = f.add(world::BuildingType::Storage, {5, 0});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_EQ(f.network.find({storage, other_storage}), nullptr);
    EXPECT_TRUE(f.network.routes().empty());
}

TEST(LogisticRoutes, HeadquartersRoutesStayWorkerRoutesNextToTheLogisticOnes) {
    // Given
    Fixture f;
    const auto hq = f.add(world::BuildingType::Headquarters, {0, 0});
    const auto storage = f.add(world::BuildingType::Storage, {6, 0});
    const auto mine = f.add_producer({0, 6});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    EXPECT_EQ(f.network.routes().size(), 3u); // hq->storage, hq->mine, storage->mine
    ASSERT_NE(f.network.find({hq, mine}), nullptr);
    EXPECT_EQ(f.network.find({hq, mine})->kind, world::RouteKind::Worker);
    ASSERT_NE(f.network.find({storage, mine}), nullptr);
    EXPECT_EQ(f.network.find({storage, mine})->kind, world::RouteKind::Logistic);
}

TEST(LogisticRoutes, AStorageGetsALogisticRouteToEverySupplyBuildingToStockIt) {
    // Given: a storage and a barracks (a Supply, not a producer)
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto barracks = f.add(world::BuildingType::Barracks, {5, 0});
    f.registry.add(barracks, world::Supply{});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({storage, barracks});
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->kind, world::RouteKind::Logistic);
}

TEST(LogisticRoutes, AStorageGetsALogisticRouteToAnAugmentationFacilityToStockIt) {
    // Given
    Fixture f;
    const auto storage = f.add(world::BuildingType::Storage, {0, 0});
    const auto facility = f.add(world::BuildingType::AugmentationFacility, {5, 0});
    f.registry.add(facility, world::Augmenter{});

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* route = f.network.find({storage, facility});
    ASSERT_NE(route, nullptr);
    EXPECT_EQ(route->kind, world::RouteKind::Logistic);
}

TEST(LogisticRoutes, ALiquidStorageGetsLiquidRoutesToBuildingsWithTanksOnly) {
    // Given: a liquid storage, an oil pump and a pipe with tanks, a mine and another liquid storage
    Fixture f;
    const auto tank = f.add(world::BuildingType::LiquidStorage, {0, 0});
    const auto pump = f.add(world::BuildingType::OilPump, {5, 0});
    const auto pipe = f.add(world::BuildingType::Pipe, {0, 5});
    const auto other_tank = f.add(world::BuildingType::LiquidStorage, {5, 5});
    const auto mine = f.add_producer({-5, 0});
    for (const auto id : {pump, pipe, other_tank, tank}) {
        f.registry.add(id, world::LiquidInventory{100});
    }

    // When
    f.network.rebuild(f.registry, f.terrain);

    // Then
    const world::Route* to_pump = f.network.find({tank, pump});
    ASSERT_NE(to_pump, nullptr);
    EXPECT_EQ(to_pump->kind, world::RouteKind::Logistic);
    EXPECT_EQ(to_pump->cargo, world::RouteCargo::Liquid);
    EXPECT_EQ(f.network.find({tank, pipe}), nullptr);
    EXPECT_EQ(f.network.find({tank, other_tank}), nullptr);
    EXPECT_EQ(f.network.find({tank, mine}), nullptr);
}

TEST(LogisticsReport, IncludesTheLiquidRoutesWithTheirCargo) {
    // Given
    Fixture f;
    const auto tank = f.add(world::BuildingType::LiquidStorage, {0, 0});
    const auto pump = f.add(world::BuildingType::OilPump, {5, 0});
    f.registry.add(pump, world::LiquidInventory{100});
    for (const auto id : {tank, pump}) {
        world::set_owner(f.registry, id, world::PlayerFaction);
    }
    f.network.rebuild(f.registry, f.terrain);

    // When
    const auto report = world::logistics_report(f.registry, f.network, world::PlayerFaction);

    // Then
    ASSERT_EQ(report.size(), 1u);
    EXPECT_EQ(report[0].key, (world::RouteKey{tank, pump}));
    EXPECT_EQ(report[0].cargo, world::RouteCargo::Liquid);
}
