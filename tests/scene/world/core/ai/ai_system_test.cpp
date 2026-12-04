#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/ai_system.hpp"
#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::FactionId Rival{2};
constexpr world::TileCoord HqTile{-7, -7}; // 14x14 centred on the spawn
constexpr world::TileCoord HqCentre{0, 0};

// A rival AI base around the spawn: its commander holding the starting ore and its finished
// headquarters, with every request the AI publishes recorded.
struct AiBase {
    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{7};
    world::EntityFactory factory = world::make_entity_factory();
    world::RouteNetwork network{world::default_route_planner()};
    std::vector<world::AiBuildStep> order;
    world::AiSystem ai{registry, bus, terrain, network, order};
    core::EntityId commander = 0;
    core::EntityId hq = 0;
    std::vector<world::BuildRequested> builds;
    std::vector<world::WorkerAssignmentRequested> assignments;
    std::vector<world::HaulersRequested> haulers;
    event::ScopedSubscription on_build = event::subscribe_scoped<world::BuildRequested>(
        bus, [this](const world::BuildRequested& request) { builds.push_back(request); });
    event::ScopedSubscription on_assign = event::subscribe_scoped<world::WorkerAssignmentRequested>(
        bus, [this](const world::WorkerAssignmentRequested& request) { assignments.push_back(request); });
    event::ScopedSubscription on_haul = event::subscribe_scoped<world::HaulersRequested>(
        bus, [this](const world::HaulersRequested& request) { haulers.push_back(request); });

    // Like a real base, with its headquarters' workers unless told how many.
    explicit AiBase(std::vector<world::AiBuildStep> build_order = world::ai_build_order(),
                    int workers = world::HeadquartersWorkers)
        : order(std::move(build_order)) {
        world::track_buildings(registry);
        for (int i = 0; i < workers; ++i) {
            world::set_owner(registry, world::spawn_worker(registry, "Worker", {0.5f, 0.5f}), Rival);
        }
        commander = *factory.spawn(registry, world::AiCommanderArchetype, "AI Commander");
        world::set_owner(registry, commander, Rival);
        registry.get<world::SolidInventory>(commander)->add(world::items::IronOre, world::StartingIronOre);
        hq = place(world::BuildingType::Headquarters, HqTile, true);
    }

    // A catalog building of `faction` on `tile`.
    core::EntityId place(world::BuildingType type, world::TileCoord tile, bool finished,
                         world::FactionId faction = Rival) {
        const core::EntityId id = *factory.spawn(registry, world::BuildingArchetype, "Building");
        world::make_building(registry, id, *world::find_construction(type), tile);
        if (finished) {
            registry.remove<world::ConstructionSite>(id);
        }
        world::set_owner(registry, id, faction);
        return id;
    }

    world::TileCoord nearest_iron() const {
        return *world::nearest_site(registry, terrain, *world::find_construction(world::BuildingType::Mine),
                                    Rival, HqCentre, world::AiClaimRadius, [this](world::TileCoord tile) {
                                        return terrain.tile_at(tile) == world::TileType::IronOre;
                                    });
    }

    void think() { ai.update(world::AiThinkInterval); }

    // Where the AI of an untouched base asks for its first mine.
    static world::TileCoord first_choice() {
        AiBase untouched;
        untouched.think();
        return untouched.builds.at(0).tile;
    }
};

} // namespace

TEST(AiSystem, NothingIsAskedBeforeTheAiThinks) {
    // Given
    AiBase base;

    // When
    base.ai.update(world::AiThinkInterval / 2.0f);

    // Then
    EXPECT_TRUE(base.builds.empty());
}

TEST(AiSystem, WithItsStartingOreTheAiAsksForAMineOnTheIronNodeNearestItsHeadquarters) {
    // Given
    AiBase base;

    // When
    base.think();

    // Then: on the iron node nearest its headquarters
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Mine);
    EXPECT_EQ(base.terrain.tile_at(base.builds[0].tile), world::TileType::IronOre);
    world::OreNode nearest{};
    for (const world::OreNode& node : base.terrain.nodes_near(HqCentre, world::AiClaimRadius)) {
        if (node.type == world::TileType::IronOre) {
            nearest = node;
            break;
        }
    }
    EXPECT_LE(std::hypot(static_cast<float>(base.builds[0].tile.x) - nearest.x,
                         static_cast<float>(base.builds[0].tile.y) - nearest.y),
              nearest.radius * world::OreNodeShapeMax + 1.0f);
    EXPECT_EQ(base.builds[0].payer, base.commander);
}

TEST(AiSystem, TheAiPlacesNothingWhileOneOfItsSitesIsUnderConstruction) {
    // Given
    AiBase base;
    base.place(world::BuildingType::Mine, base.nearest_iron(), false);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.builds.empty());
}

TEST(AiSystem, TheNextStepIsPaidByWhateverOfItsOwnHoldsTheCost) {
    // Given: its iron mine stands, holding 200 ore; the commander has only 100 left
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    base.registry.get<world::SolidInventory>(mine)->add(world::items::IronOre, 200);
    base.registry.get<world::SolidInventory>(base.commander)->remove(world::items::IronOre, 100);

    // When
    base.think();

    // Then: a storage near the headquarters, paid by the mine
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Storage);
    EXPECT_EQ(base.builds[0].payer, mine);
    EXPECT_LE(std::abs(base.builds[0].tile.x - HqCentre.x), world::AiBuildRadius);
    EXPECT_LE(std::abs(base.builds[0].tile.y - HqCentre.y), world::AiBuildRadius);
}

TEST(AiSystem, TheAiStaffsItsOwnFinishedWorkplacesButNoOneElses) {
    // Given: its mine and the player's, and idle workers of its own
    AiBase base;
    const core::EntityId own = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    base.place(world::BuildingType::Mine, {30, 30}, true, world::PlayerFaction);
    for (int i = 0; i < 20; ++i) {
        world::set_owner(base.registry, world::spawn_worker(base.registry, "Worker", {0.5f, 0.5f}), Rival);
    }

    // When
    base.think();

    // Then: the minimum crew, then the rest, all to its own mine
    int total = 0;
    for (const auto& assignment : base.assignments) {
        EXPECT_EQ(assignment.building, own);
        total += assignment.count;
    }
    EXPECT_EQ(total, base.registry.get<world::Staffing>(own)->needed);
}

TEST(AiSystem, TheAiPutsTakeHaulersOnEachOfItsLogisticRoutes) {
    // Given: its storage and its mine, linked by a logistic route
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then
    ASSERT_FALSE(base.haulers.empty()); // the first is the route's minimum; a long route also asks for extras
    EXPECT_EQ(base.haulers[0].route, (world::RouteKey{storage, mine}));
    EXPECT_EQ(base.haulers[0].mode, world::HaulMode::Take);
    EXPECT_EQ(base.haulers[0].count, world::AiHaulersPerRoute);
}

TEST(AiSystem, AStepWithNowhereToStandIsOnlyLookedForAgainAfterTheRetryInterval) {
    // Given: everything around the headquarters is taken, so the AI finds no site
    AiBase base;
    const int far = world::AiClaimRadius + 10;
    std::vector<core::EntityId> walls;
    for (const auto& [tile, size] : std::vector<std::pair<world::TileCoord, world::TileSize>>{
             {{-far, -far}, {2 * far, far - 2}},  // above
             {{-far, 3}, {2 * far, far}},         // below
             {{-far, -2}, {far - 2, 5}},          // left
             {{3, -2}, {far, 5}}}) {              // right
        const core::EntityId wall = base.registry.create("Wall");
        base.registry.add(wall, world::Building{world::BuildingType::Storage, tile, size});
        walls.push_back(wall);
    }
    base.think();
    ASSERT_TRUE(base.builds.empty());

    // When: the land frees up
    for (const core::EntityId wall : walls) {
        base.registry.destroy(wall);
    }
    base.think();
    const std::size_t before_retry = base.builds.size();
    base.ai.update(world::AiSiteRetryInterval);

    // Then
    EXPECT_EQ(before_retry, 0u);
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Mine);
}

TEST(AiSystem, TheAiSkipsOreItsWorkersCannotWalkTo) {
    // Given: the site the AI would pick walled in by a ring of buildings, a tile off its
    // footprint (so the walkway around it is free, but nobody can get in)
    AiBase base;
    const world::TileCoord walled = AiBase::first_choice();
    for (int y = walled.y - 2; y <= walled.y + 7; ++y) {
        for (int x = walled.x - 2; x <= walled.x + 7; ++x) {
            if (x == walled.x - 2 || x == walled.x + 7 || y == walled.y - 2 || y == walled.y + 7) {
                const core::EntityId wall = base.registry.create("Wall");
                base.registry.add(wall, world::Building{world::BuildingType::Pipe, {x, y}});
            }
        }
    }

    // When
    base.think();

    // Then: a mine elsewhere, away from the walled-in spot
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Mine);
    EXPECT_GE(std::hypot(base.builds[0].tile.x - walled.x, base.builds[0].tile.y - walled.y),
              static_cast<float>(world::AiUnreachableRadius));
    EXPECT_EQ(base.terrain.tile_at(base.builds[0].tile), world::TileType::IronOre);
}

TEST(AiSystem, TheAiLeavesOreGuardedByAnEnemyArmyForAnotherNode) {
    // Given: a player squad on the site the AI would pick
    AiBase base;
    const world::TileCoord guarded = AiBase::first_choice();
    for (int i = 0; i < 4; ++i) {
        world::set_owner(base.registry,
                         world::spawn_soldier(base.registry, "Soldier",
                                              {static_cast<float>(guarded.x) + 0.5f, static_cast<float>(guarded.y) + 0.5f}),
                         world::PlayerFaction);
    }

    // When
    base.think();

    // Then: a mine on iron, out of the squad's reach
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Mine);
    EXPECT_EQ(base.terrain.tile_at(base.builds[0].tile), world::TileType::IronOre);
    EXPECT_GT(std::hypot(base.builds[0].tile.x - guarded.x, base.builds[0].tile.y - guarded.y),
              static_cast<float>(world::AiDangerRadius));
}

TEST(AiSystem, WithoutAnyIncomeYetTheAiKeepsItsOreForItsFirstMineRatherThanSkippingAhead) {
    // Given: everything outside the spawn clearing (always grass, no ore) is taken, so no
    // iron mine can stand anywhere while a storage still fits by the headquarters
    AiBase base;
    const int far = world::AiClaimRadius + 40;
    const int clear = world::SpawnClearRadius;
    for (const auto& [tile, size] : std::vector<std::pair<world::TileCoord, world::TileSize>>{
             {{-far, -far}, {2 * far, far - clear}},             // above
             {{-far, clear + 1}, {2 * far, far}},                // below
             {{-far, -clear}, {far - clear, 2 * clear + 1}},     // left
             {{clear + 1, -clear}, {far, 2 * clear + 1}}}) {     // right
        const core::EntityId wall = base.registry.create("Wall");
        base.registry.add(wall, world::Building{world::BuildingType::Pipe, tile, size});
    }

    // When
    base.think();

    // Then: no storage bought with the ore the first mine needs
    EXPECT_TRUE(base.builds.empty());
    EXPECT_EQ(base.registry.get<world::SolidInventory>(base.commander)->count(world::items::IronOre),
              world::StartingIronOre);
}

TEST(AiSystem, TheAiHaulsInputsIntoFactoriesAndSuppliesAndOutputsOutOfThem) {
    // Given: its storage with routes to a steelworks (inputs and output), a barracks (only
    // takes) and a coal generator (only burns)
    AiBase base;
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    const core::EntityId steelworks = base.place(world::BuildingType::Steelworks, {10, 6}, true);
    const core::EntityId barracks = base.place(world::BuildingType::Barracks, {-20, -4}, true);
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {-7, -20}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then
    const auto mode_to = [&](core::EntityId to) -> std::optional<world::HaulMode> {
        for (const auto& request : base.haulers) {
            if (request.route == world::RouteKey{storage, to}) {
                return request.mode;
            }
        }
        return std::nullopt;
    };
    EXPECT_EQ(mode_to(steelworks), world::HaulMode::Both);
    EXPECT_EQ(mode_to(barracks), world::HaulMode::Put);
    EXPECT_EQ(mode_to(generator), world::HaulMode::Put);
}

namespace {

// An AI base whose build order is only `order`, its storage holding plenty of what buildings
// cost, and `workers` idle workers of its own.
struct ChainBase : AiBase {
    ChainBase(std::vector<world::AiBuildStep> build_order, int workers)
        : AiBase(std::move(build_order), workers) {
        storage = place(world::BuildingType::Storage, {10, -2}, true);
        auto& stock = *registry.get<world::SolidInventory>(storage);
        stock.add(world::items::IronOre, 1000);
        stock.add(world::items::Steel, 1000);
        stock.add(world::items::CopperOre, 500);
    }

    core::EntityId storage = 0;

    // An own finished building drawing `kw` of power.
    void consumer(float kw) {
        const core::EntityId id = registry.create("Consumer");
        registry.add(id, world::Building{world::BuildingType::Storage, {-9, 8}, {1, 1}});
        registry.add(id, world::PowerConsumer{kw});
        world::set_owner(registry, id, Rival);
    }
};

} // namespace

TEST(AiSystem, TheAiKeepsSomeIdleWorkersToBuildWith) {
    // Given: its mine needs 10 workers, it has 15 idle
    AiBase base(world::ai_build_order(), 15);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);

    // When
    base.think();

    // Then: 10 stay idle for construction
    int total = 0;
    for (const auto& assignment : base.assignments) {
        EXPECT_EQ(assignment.building, mine);
        total += assignment.count;
    }
    EXPECT_EQ(total, 15 - world::AiBuilderReserve);
}

TEST(AiSystem, ABuildingItsPowerCouldNotFeedIsPrecededByACoalGenerator) {
    // Given: 900 of its headquarters' 1000 kW used, a steelworks (200 kW) next
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);
    base.consumer(900.0f);

    // When
    base.think();

    // Then
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::CoalGenerator);
}

TEST(AiSystem, WithoutTheMeansForAGeneratorABuildingThatStillFitsTheSupplyGoesAhead) {
    // Given: 700 of its headquarters' 1000 kW used, a steelworks (200 kW) next, and no steel
    // for a coal generator (steel is what the steelworks makes)
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);
    base.consumer(700.0f);
    auto& stock = *base.registry.get<world::SolidInventory>(base.storage);
    stock.remove(world::items::Steel, stock.count(world::items::Steel));

    // When
    base.think();

    // Then
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Steelworks);
}

TEST(AiSystem, WithoutTheMeansForAGeneratorABuildingThePowerCouldNotFeedWaits) {
    // Given: 900 of its headquarters' 1000 kW used, a steelworks (200 kW) next, no steel
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);
    base.consumer(900.0f);
    auto& stock = *base.registry.get<world::SolidInventory>(base.storage);
    stock.remove(world::items::Steel, stock.count(world::items::Steel));

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.builds.empty());
}

TEST(AiSystem, ABuildingThatWouldEatIntoThePowerMarginIsPrecededByACoalGenerator) {
    // Given: 700 of its headquarters' 1000 kW used, a steelworks (200 kW) next: 900 kW fits,
    // but leaves less than the margin
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);
    base.consumer(700.0f);

    // When
    base.think();

    // Then
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::CoalGenerator);
}

TEST(AiSystem, ABuildingItsWorkersCouldNotStaffIsPrecededByAHouse) {
    // Given: 30 workers, a steelworks (50) next
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 30);

    // When
    base.think();

    // Then
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::House);
}

TEST(AiSystem, WithPowerAndWorkersToSpareTheStepItselfIsBuilt) {
    // Given: 100 workers and the headquarters' power unused
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);

    // When
    base.think();

    // Then
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Steelworks);
}

TEST(AiSystem, WithoutTheSteelForAHouseTheStepIsBuiltUnderstaffed) {
    // Given: 30 workers for a steelworks needing 50, and no steel anywhere to build a house
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 30);
    base.registry.get<world::SolidInventory>(base.storage)->remove(world::items::Steel, 1000);

    // When
    base.think();

    // Then: the steelworks anyway (its steel is what will pay for houses)
    ASSERT_EQ(base.builds.size(), 1u);
    EXPECT_EQ(base.builds[0].type, world::BuildingType::Steelworks);
}

TEST(AiSystem, TheAiLeavesAWalkwayAroundWhatItBuilds) {
    // Given: its headquarters and storage by the spot nearest home
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);

    // When
    base.think();

    // Then: no building on the ring of tiles around the new footprint
    ASSERT_EQ(base.builds.size(), 1u);
    const world::TileCoord origin = base.builds[0].tile;
    const world::TileSize size = world::find_construction(world::BuildingType::Steelworks)->size;
    for (int y = origin.y - 1; y <= origin.y + size.height; ++y) {
        for (int x = origin.x - 1; x <= origin.x + size.width; ++x) {
            EXPECT_EQ(world::building_at(base.registry, {x, y}), 0u) << "(" << x << ", " << y << ")";
        }
    }
}

TEST(AiSystem, ALongerLogisticRouteGetsMoreHaulers) {
    // Given: its iron mine, and its storage on the far side of the headquarters with a
    // barracks right beside it
    AiBase base;
    const world::TileCoord iron = base.nearest_iron();
    const core::EntityId mine = base.place(world::BuildingType::Mine, iron, true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {-iron.x, -iron.y}, true);
    const core::EntityId barracks = base.place(world::BuildingType::Barracks, {-iron.x, -iron.y + 4}, true);
    base.network.rebuild(base.registry, base.terrain);
    ASSERT_GT(base.network.find({storage, mine})->tiles.size(), 2u * static_cast<std::size_t>(world::AiTilesPerHauler));

    // When
    base.think();

    // Then
    int to_barracks = 0;
    int to_mine = 0;
    for (const auto& request : base.haulers) {
        to_barracks += request.route == world::RouteKey{storage, barracks} ? request.count : 0;
        to_mine += request.route == world::RouteKey{storage, mine} ? request.count : 0;
    }
    EXPECT_EQ(to_barracks, world::AiHaulersPerRoute);
    EXPECT_GT(to_mine, to_barracks);
}

TEST(AiSystem, HaulersAreOnlyTakenFromIdleWorkersBeyondTheBuilderReserve) {
    // Given: a long route that would want several haulers, and 1 idle worker beyond the reserve
    AiBase base(world::ai_build_order(), world::AiBuilderReserve + 1);
    const world::TileCoord iron = base.nearest_iron();
    const core::EntityId mine = base.place(world::BuildingType::Mine, iron, true);
    base.registry.remove<world::Staffing>(mine); // only the haulers want workers here
    const core::EntityId storage = base.place(world::BuildingType::Storage, {-iron.x, -iron.y}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then
    int asked = 0;
    for (const auto& request : base.haulers) {
        asked += request.route == world::RouteKey{storage, mine} ? request.count : 0;
    }
    EXPECT_EQ(asked, 1);
}

TEST(AiSystem, EveryRouteGetsItsMinimumHaulersBeforeWorkplacesAreStaffed) {
    // Given: a mine needing workers and its route to the storage, with only two workers to spare
    AiBase base(world::ai_build_order(), world::AiBuilderReserve + world::AiHaulersPerRoute);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then: they haul; nobody is left to staff the mine
    ASSERT_EQ(base.haulers.size(), 1u);
    EXPECT_EQ(base.haulers[0].route, (world::RouteKey{storage, mine}));
    EXPECT_EQ(base.haulers[0].count, world::AiHaulersPerRoute);
    EXPECT_TRUE(base.assignments.empty());
}

namespace {

// `count` of its workers made `what` (a hauler of `route`, or working at `workplace`).
void employ(AiBase& base, int count, const std::optional<world::RouteKey>& route, core::EntityId workplace = 0) {
    for (int i = 0; i < count; ++i) {
        const core::EntityId id = world::spawn_worker(base.registry, "Worker", {0.5f, 0.5f});
        world::set_owner(base.registry, id, Rival);
        base.registry.get<world::Worker>(id)->state = world::WorkerState::Working;
        if (route) {
            base.registry.add(id, world::Hauler{*route, world::HaulMode::Take, true});
        } else {
            base.registry.get<world::Worker>(id)->workplace = workplace;
        }
    }
}

// A finished steelworks that holds what it consumes, so the AI does not take its workers back.
core::EntityId place_fed_steelworks(AiBase& base, world::TileCoord tile) {
    const core::EntityId id = base.place(world::BuildingType::Steelworks, tile, true);
    base.registry.get<world::SolidInventory>(id)->add(world::items::IronOre, 10);
    base.registry.get<world::SolidInventory>(id)->add(world::items::Coal, 10);
    return id;
}

} // namespace

TEST(AiSystem, FactoriesAreStaffedBeforeMines) {
    // Given: a mine built first, then a steelworks, and just enough workers for the steelworks
    AiBase base({}, world::AiBuilderReserve + 50);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId steelworks = place_fed_steelworks(base, {4, 4});

    // When
    base.think();

    // Then: the mine's minimum crew, then the steelworks gets all the rest, the mine nothing more
    ASSERT_EQ(base.assignments.size(), 2u);
    EXPECT_EQ(base.assignments[0].building, mine);
    EXPECT_EQ(base.assignments[0].count, world::AiMineMinimumCrew);
    EXPECT_EQ(base.assignments[1].building, steelworks);
    EXPECT_EQ(base.assignments[1].count, 50 - world::AiMineMinimumCrew);
}

TEST(AiSystem, ShortOfWorkersTheAiCallsBackExtraHaulers) {
    // Given: a steelworks with nobody, no idle worker beyond the reserve, and five haulers on
    // a mine's route (two would do)
    AiBase base({}, world::AiBuilderReserve);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    base.registry.remove<world::Staffing>(mine);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    place_fed_steelworks(base, {-8, 4});
    base.network.rebuild(base.registry, base.terrain);
    employ(base, 5, world::RouteKey{storage, mine});

    // When
    base.think();

    // Then: three of them come back
    const auto back = std::find_if(base.haulers.begin(), base.haulers.end(), [&](const auto& request) {
        return request.route == world::RouteKey{storage, mine} && request.count < 0;
    });
    ASSERT_NE(back, base.haulers.end());
    EXPECT_EQ(back->count, -(5 - world::AiHaulersPerRoute));
}

TEST(AiSystem, ShortOfWorkersTheAiCallsBackTheMinersOfAnOreInSurplus) {
    // Given: a steelworks with nobody, an iron mine fully staffed while its storage already
    // holds more iron ore than it needs, and no worker to spare
    AiBase base({}, world::AiBuilderReserve);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.registry.get<world::SolidInventory>(storage)->add(world::items::IronOre, world::AiOreSurplus);
    place_fed_steelworks(base, {-8, 4});
    employ(base, base.registry.get<world::Staffing>(mine)->needed, std::nullopt, mine);

    // When
    base.think();

    // Then
    const auto back = std::find_if(base.assignments.begin(), base.assignments.end(),
                                   [&](const auto& request) { return request.building == mine && request.count < 0; });
    ASSERT_NE(back, base.assignments.end());
    EXPECT_EQ(back->count, -base.registry.get<world::Staffing>(mine)->needed);
}

TEST(AiSystem, WhileACoalGeneratorWaitsForFuelTheAiAddsNoConsumerOnItsPower) {
    // Given: 900 of the headquarters' 1000 kW used, and a finished coal generator with no coal yet
    ChainBase base({{world::BuildingType::Steelworks, std::nullopt}}, 100);
    base.consumer(900.0f);
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {-12, -8}, true);
    base.registry.get<world::Generator>(generator)->running = false;
    base.registry.get<world::Generator>(generator)->output_kw = 0.0f;

    // When
    base.think();

    // Then: neither the steelworks (it would black the base out) nor another generator
    EXPECT_TRUE(base.builds.empty());
}

TEST(AiSystem, ARouteWithoutItsHaulersCallsBackTheMinersOfAnOreInSurplus) {
    // Given: its coal generator's route without a hauler, no worker to spare, and an iron mine
    // fully staffed while the storage holds more iron ore than it needs
    AiBase base({}, world::AiBuilderReserve);
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.registry.get<world::SolidInventory>(storage)->add(world::items::IronOre, world::AiOreSurplus);
    base.place(world::BuildingType::CoalGenerator, {-8, 10}, true);
    employ(base, base.registry.get<world::Staffing>(mine)->needed, std::nullopt, mine);
    employ(base, world::AiHaulersPerRoute, world::RouteKey{storage, mine});
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then
    const auto back = std::find_if(base.assignments.begin(), base.assignments.end(),
                                   [&](const auto& request) { return request.building == mine && request.count < 0; });
    EXPECT_NE(back, base.assignments.end());
}

namespace {

// The ore cap of a faction whose only storage is `storage`: its share of the storage's room.
int ore_cap(AiBase& base, core::EntityId storage) {
    const auto capacity = static_cast<float>(base.registry.get<world::SolidInventory>(storage)->capacity());
    return static_cast<int>(capacity * world::AiStockShare) * world::items::IronOre.max_stack;
}

} // namespace

TEST(AiSystem, AMineWhoseOreFillsItsShareOfTheStoragesGetsNoHaulers) {
    // Given: its storage already holding its share of iron ore, and an iron mine's route
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.registry.get<world::SolidInventory>(storage)->add(world::items::IronOre, ore_cap(base, storage));
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then: the room is kept for the other goods (coal for the generators)
    EXPECT_TRUE(std::none_of(base.haulers.begin(), base.haulers.end(), [&](const auto& request) {
        return request.route == world::RouteKey{storage, mine} && request.count > 0;
    }));
}

TEST(AiSystem, OnceAnOreFillsItsShareOfTheStoragesItsMinesHaulersAreCalledBack) {
    // Given: three haulers on an iron mine's route, and the storage holding its share of iron ore
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.registry.get<world::SolidInventory>(storage)->add(world::items::IronOre, ore_cap(base, storage));
    base.network.rebuild(base.registry, base.terrain);
    employ(base, 3, world::RouteKey{storage, mine});

    // When
    base.think();

    // Then: all three come back
    const auto back = std::find_if(base.haulers.begin(), base.haulers.end(), [&](const auto& request) {
        return request.route == world::RouteKey{storage, mine} && request.count < 0;
    });
    ASSERT_NE(back, base.haulers.end());
    EXPECT_EQ(back->count, -3);
}

TEST(AiSystem, AnOreRouteLeftWithoutHaulersStaysSoUntilTheStockFallsWellBelowItsShare) {
    // Given: an iron mine's route without haulers, the storage just below its share of iron ore
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    base.registry.get<world::SolidInventory>(storage)->add(world::items::IronOre, ore_cap(base, storage) - 1);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then: no hauler goes back on it for one ore used (they would come and go every second)
    EXPECT_TRUE(std::none_of(base.haulers.begin(), base.haulers.end(), [&](const auto& request) {
        return request.route == world::RouteKey{storage, mine} && request.count > 0;
    }));
}

TEST(AiSystem, AFactoryWhoseProductFillsItsShareOfTheStoragesIsLeftWithoutWorkers) {
    // Given: a staffed weapon factory, and its storage holding its share of weapons (one per
    // slot)
    AiBase base;
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    const core::EntityId factory = base.place(world::BuildingType::WeaponFactory, {-12, 4}, true);
    auto& stock = *base.registry.get<world::SolidInventory>(storage);
    stock.add(world::items::Weapon, static_cast<int>(static_cast<float>(stock.capacity()) * world::AiStockShare));
    const int staff = base.registry.get<world::Staffing>(factory)->needed;
    employ(base, staff, std::nullopt, factory);

    // When
    base.think();

    // Then: its workers come back, so the weapons stop eating the room of the other goods
    const auto back = std::find_if(base.assignments.begin(), base.assignments.end(),
                                   [&](const auto& request) { return request.building == factory; });
    ASSERT_NE(back, base.assignments.end());
    EXPECT_EQ(back->count, -staff);
}

TEST(AiSystem, ACoalGeneratorsRouteGetsItsHaulersBeforeTheOtherRoutes) {
    // Given: its storage with routes to a steelworks (built first) and a coal generator, and
    // only enough workers for one route's haulers
    AiBase base({}, world::AiBuilderReserve + world::AiHaulersPerRoute);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    const core::EntityId steelworks = base.place(world::BuildingType::Steelworks, {10, 6}, true);
    base.registry.remove<world::Staffing>(steelworks); // only the haulers want workers here
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {-7, -20}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then: the generator's coal comes first
    ASSERT_FALSE(base.haulers.empty());
    EXPECT_EQ(base.haulers[0].route, (world::RouteKey{storage, generator}));
    EXPECT_EQ(base.haulers[0].count, world::AiHaulersPerRoute);
}

TEST(AiSystem, ShortOfWorkersTheAiLeavesTheHaulersOfACoalGeneratorAlone) {
    // Given: a steelworks with nobody, no idle worker beyond the reserve, and five haulers on
    // its coal generator's route
    AiBase base({}, world::AiBuilderReserve);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, -2}, true);
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {-7, -20}, true);
    base.place(world::BuildingType::Steelworks, {-8, 4}, true);
    base.network.rebuild(base.registry, base.terrain);
    employ(base, 5, world::RouteKey{storage, generator});

    // When
    base.think();

    // Then: none of them is called back
    const auto back = std::find_if(base.haulers.begin(), base.haulers.end(), [&](const auto& request) {
        return request.route == world::RouteKey{storage, generator} && request.count < 0;
    });
    EXPECT_EQ(back, base.haulers.end());
}

namespace {

// An AI base with a finished barracks holding `weapons` and `soldiers` soldiers of its own
// (armed when `armed`), its recruit requests recorded.
struct BarracksBase : AiBase {
    BarracksBase(int weapons, int soldiers, bool armed) : AiBase({}) {
        barracks = place(world::BuildingType::Barracks, {6, 6}, true);
        registry.get<world::SolidInventory>(barracks)->add(world::items::Weapon, weapons);
        for (int i = 0; i < soldiers; ++i) {
            const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {9.5f, 0.5f});
            world::set_owner(registry, soldier, Rival);
            if (armed) {
                registry.get<world::SolidInventory>(soldier)->add(world::items::Weapon, 1);
            }
        }
    }

    core::EntityId barracks = 0;
    std::vector<world::SoldierRecruitRequested> recruits;
    event::ScopedSubscription on_recruit = event::subscribe_scoped<world::SoldierRecruitRequested>(
        bus, [this](const world::SoldierRecruitRequested& request) { recruits.push_back(request); });
};

} // namespace

TEST(AiSystem, TheAiRecruitsAtItsBarracksWhileItHoldsAWeaponForTheRecruit) {
    // Given: three weapons in the barracks, no soldier yet
    BarracksBase base(3, 0, false);
    base.registry.get<world::SolidInventory>(base.barracks)->add(world::items::Ammo, world::items::Ammo.max_stack);

    // When
    base.think();

    // Then: one recruit per decision
    ASSERT_EQ(base.recruits.size(), 1u);
    EXPECT_EQ(base.recruits[0].building, base.barracks);
}

TEST(AiSystem, TheAiRecruitsNobodyWithoutAWeaponLeftForThem) {
    // Given: two weapons, already waited for by two unarmed soldiers
    BarracksBase base(2, 2, false);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.recruits.empty());
}

TEST(AiSystem, TheAiRecruitsNoMoreThanItsArmySize) {
    // Given: a full army, all armed, and weapons to spare
    BarracksBase base(5, world::AiArmySize, true);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.recruits.empty());
}

namespace {

constexpr world::FactionId Enemy{1};

// An AI base with `soldiers` armed soldiers of its own around the headquarters, its attack and
// move orders recorded. Soldier ids ascend, so the first ones are the home guard.
struct AttackBase : AiBase {
    explicit AttackBase(int soldiers) : AiBase({}) {
        for (int i = 0; i < soldiers; ++i) {
            const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {9.5f, 0.5f});
            world::set_owner(registry, soldier, Rival);
            registry.get<world::SolidInventory>(soldier)->add(world::items::Weapon, 1);
            registry.get<world::SolidInventory>(soldier)->add(world::items::Ammo, 10);
            army.push_back(soldier);
        }
    }

    std::vector<core::EntityId> army;
    std::vector<world::UnitsAttackRequested> attacks;
    std::vector<world::UnitsMoveRequested> moves;
    event::ScopedSubscription on_attack = event::subscribe_scoped<world::UnitsAttackRequested>(
        bus, [this](const world::UnitsAttackRequested& request) { attacks.push_back(request); });
    event::ScopedSubscription on_move = event::subscribe_scoped<world::UnitsMoveRequested>(
        bus, [this](const world::UnitsMoveRequested& request) { moves.push_back(request); });
};

} // namespace

TEST(AiSystem, BelowTheAttackArmySizeTheAiSendsNobody) {
    // Given: one armed soldier short, and an enemy mine
    AttackBase base(world::AiAttackArmySize - 1);
    base.place(world::BuildingType::Mine, {60, 0}, true, Enemy);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.attacks.empty());
}

TEST(AiSystem, ASoldierWithoutAmmoDoesNotCountTowardsTheAttackArmy) {
    // Given: the attack army size, one of them out of ammo
    AttackBase base(world::AiAttackArmySize);
    base.registry.get<world::SolidInventory>(base.army.back())->remove(world::items::Ammo, 10);
    base.place(world::BuildingType::Mine, {60, 0}, true, Enemy);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.attacks.empty());
}

TEST(AiSystem, AReadyArmySendsAllButTheHomeGuardAgainstTheNearestEnemyBuilding) {
    // Given: a ready army, a nearer and a farther enemy mine
    AttackBase base(world::AiAttackArmySize);
    const core::EntityId near = base.place(world::BuildingType::Mine, {60, 0}, true, Enemy);
    base.place(world::BuildingType::Mine, {100, 0}, true, world::FactionId{3});

    // When
    base.think();

    // Then: everyone but the first AiHomeGuard soldiers attacks the near one
    ASSERT_EQ(base.attacks.size(), 1u);
    EXPECT_EQ(base.attacks[0].target, near);
    EXPECT_EQ(base.attacks[0].units,
              std::vector<core::EntityId>(base.army.begin() + world::AiHomeGuard, base.army.end()));
}

TEST(AiSystem, TheAiDoesNotOrderTheSameAttackAgainWhileItsGroupAlreadyHasIt) {
    // Given: an attack already ordered (the orders are what the ShootSystem would give)
    AttackBase base(world::AiAttackArmySize);
    const core::EntityId target = base.place(world::BuildingType::Mine, {60, 0}, true, Enemy);
    base.think();
    for (const core::EntityId soldier : base.attacks.at(0).units) {
        base.registry.add(soldier, world::AttackOrder{target, std::nullopt});
    }
    base.attacks.clear();

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.attacks.empty());
}

TEST(AiSystem, TheAiIgnoresUnfinishedAndOwnBuildingsAsTargets) {
    // Given: a ready army, an enemy site under construction and a finished building of its own
    AttackBase base(world::AiAttackArmySize);
    base.place(world::BuildingType::Mine, {60, 0}, false, Enemy);
    base.place(world::BuildingType::Mine, {80, 0}, true, Rival);

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.attacks.empty());
}

TEST(AiSystem, WhenTheTargetIsDestroyedTheGroupGoesForTheNextOne) {
    // Given: an attack on the nearer of two enemy mines
    AttackBase base(world::AiAttackArmySize);
    const core::EntityId near = base.place(world::BuildingType::Mine, {60, 0}, true, Enemy);
    const core::EntityId far = base.place(world::BuildingType::Mine, {100, 0}, true, Enemy);
    base.think();
    base.registry.destroy(near);
    base.attacks.clear();

    // When
    base.think();

    // Then
    ASSERT_EQ(base.attacks.size(), 1u);
    EXPECT_EQ(base.attacks[0].target, far);
}

TEST(AiSystem, WhenNoTargetIsLeftSoldiersFarFromHomeWalkBackToTheHeadquarters) {
    // Given: a ready army, one of its soldiers far away and the others at home, no enemy building
    AttackBase base(world::AiAttackArmySize);
    const core::EntityId away = base.army.back();
    base.registry.get<world::Position>(away)->point = {60.5f, 0.5f};

    // When
    base.think();

    // Then
    EXPECT_TRUE(base.attacks.empty());
    ASSERT_EQ(base.moves.size(), 1u);
    EXPECT_EQ(base.moves[0].units, std::vector<core::EntityId>{away});
    EXPECT_LT(std::hypot(static_cast<float>(base.moves[0].goal.x), static_cast<float>(base.moves[0].goal.y)),
              static_cast<float>(world::AiRallyRadius));
}

TEST(AiSystem, TheAiPrefersTheBuildingThatBlockedItsExpansion) {
    // Given: an enemy HQ founded before the AI's own claims the iron node the AI wants, and
    // a nearer enemy mine; the AI has a ready army and wants an iron mine
    AttackBase base(world::AiAttackArmySize);
    base.order = {{world::BuildingType::Mine, world::TileType::IronOre}};
    // Rebuild the AI with that order (the system keeps its own copy)
    world::AiSystem ai(base.registry, base.bus, base.terrain, base.network, base.order);
    const world::TileCoord iron = base.nearest_iron();
    const core::EntityId blocker = base.place(world::BuildingType::Headquarters, {iron.x - 7, iron.y - 7}, true, Enemy);
    const core::EntityId nearer = base.place(world::BuildingType::Mine, {10, 10}, true, Enemy);
    base.registry.destroy(base.hq);
    base.hq = base.place(world::BuildingType::Headquarters, HqTile, true);

    // When
    ai.update(world::AiThinkInterval);

    // Then
    ASSERT_EQ(base.attacks.size(), 1u);
    EXPECT_EQ(base.attacks[0].target, blocker);
    EXPECT_NE(base.attacks[0].target, nearer);
}
