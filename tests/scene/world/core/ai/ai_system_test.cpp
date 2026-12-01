#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/ai/ai_system.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/components/building.hpp"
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
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::FactionId Rival{2};
constexpr world::TileCoord HqTile{-2, -2}; // 5x5 inside the spawn clearing
constexpr world::TileCoord HqCentre{0, 0};

// A rival AI base around the spawn: its commander holding the starting ore and its finished
// headquarters, with every request the AI publishes recorded.
struct AiBase {
    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{7};
    world::EntityFactory factory = world::make_entity_factory();
    world::RouteNetwork network{world::default_route_planner()};
    world::AiSystem ai{registry, bus, terrain, network};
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

    AiBase() {
        world::track_buildings(registry);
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

    // Then
    ASSERT_EQ(base.assignments.size(), 1u);
    EXPECT_EQ(base.assignments[0].building, own);
    EXPECT_EQ(base.assignments[0].count, base.registry.get<world::Staffing>(own)->needed);
}

TEST(AiSystem, TheAiPutsTakeHaulersOnEachOfItsLogisticRoutes) {
    // Given: its storage and its mine, linked by a logistic route
    AiBase base;
    const core::EntityId mine = base.place(world::BuildingType::Mine, base.nearest_iron(), true);
    const core::EntityId storage = base.place(world::BuildingType::Storage, {4, -2}, true);
    base.network.rebuild(base.registry, base.terrain);

    // When
    base.think();

    // Then
    ASSERT_EQ(base.haulers.size(), 1u);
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
    // Given: the site the AI would pick walled in by a ring of buildings
    AiBase base;
    const world::TileCoord walled = AiBase::first_choice();
    for (int y = walled.y - 1; y <= walled.y + 2; ++y) {
        for (int x = walled.x - 1; x <= walled.x + 2; ++x) {
            if (x == walled.x - 1 || x == walled.x + 2 || y == walled.y - 1 || y == walled.y + 2) {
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
    const core::EntityId storage = base.place(world::BuildingType::Storage, {4, -2}, true);
    const core::EntityId steelworks = base.place(world::BuildingType::Steelworks, {4, 2}, true);
    const core::EntityId barracks = base.place(world::BuildingType::Barracks, {-6, 4}, true);
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {-6, -6}, true);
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
