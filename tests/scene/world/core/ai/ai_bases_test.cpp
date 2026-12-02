#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/ai/ai_bases.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/persistent.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/pathfinder.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

float distance_from_spawn(world::TileCoord tile) {
    return std::hypot(static_cast<float>(tile.x), static_cast<float>(tile.y));
}

float gap(world::TileCoord a, world::TileCoord b) {
    return std::hypot(static_cast<float>(a.x - b.x), static_cast<float>(a.y - b.y));
}

} // namespace

TEST(AiBaseSites, EachBaseStandsOnDryGrassFarFromTheSpawnAndFromTheOthers) {
    const world::TileSize size = world::find_construction(world::BuildingType::Headquarters)->size;
    for (const std::uint64_t seed : {1ull, 7ull, 42ull, 2024ull}) {
        // Given
        const world::Terrain terrain(seed);

        // When
        const std::vector<world::TileCoord> sites = world::ai_base_sites(terrain, 3);

        // Then
        ASSERT_EQ(sites.size(), 3u) << "seed " << seed;
        for (std::size_t i = 0; i < sites.size(); ++i) {
            EXPECT_GE(distance_from_spawn(sites[i]), *std::min_element(world::AiBaseRings.begin(), world::AiBaseRings.end()) - world::AiSiteSearchRadius)
                << "seed " << seed;
            EXPECT_GT(distance_from_spawn(sites[i]), static_cast<float>(world::StartingAreaRadius));
            for (const world::TileCoord tile :
                 world::footprint_tiles(world::Building{world::BuildingType::Headquarters, sites[i], size})) {
                EXPECT_EQ(terrain.tile_at(tile), world::TileType::Grass) << "seed " << seed;
            }
            for (std::size_t j = i + 1; j < sites.size(); ++j) {
                EXPECT_GE(gap(sites[i], sites[j]), world::MinAiBaseGap) << "seed " << seed;
            }
        }
    }
}

TEST(AiBaseSites, TheSameSeedGivesTheSameSites) {
    // Given
    const world::Terrain first(99);
    const world::Terrain second(99);

    // When
    const auto a = world::ai_base_sites(first, 3);
    const auto b = world::ai_base_sites(second, 3);

    // Then
    ASSERT_EQ(a.size(), 3u);
    EXPECT_EQ(a, b);
}

TEST(StartAiBases, EachBaseGetsACommanderOfItsOwnFactionThatAsksForItsHeadquarters) {
    // Given
    core::Registry registry;
    const world::EntityFactory factory = world::make_entity_factory();
    const world::Terrain terrain(7);

    // When
    const std::vector<world::BuildRequested> requests = world::start_ai_bases(registry, factory, terrain, 3);

    // Then: one headquarters per site, each paid by a different commander
    const std::vector<world::TileCoord> sites = world::ai_base_sites(terrain, 3);
    ASSERT_EQ(requests.size(), sites.size());
    std::vector<world::FactionId> factions;
    for (std::size_t i = 0; i < requests.size(); ++i) {
        const world::BuildRequested& request = requests[i];
        EXPECT_EQ(request.type, world::BuildingType::Headquarters);
        EXPECT_EQ(request.tile, sites[i]);
        ASSERT_TRUE(registry.has<world::AiCommander>(request.payer));
        EXPECT_EQ(registry.get<world::Persistent>(request.payer)->archetype, world::AiCommanderArchetype);
        EXPECT_EQ(registry.get<world::SolidInventory>(request.payer)->count(world::items::IronOre),
                  world::StartingIronOre);
        const world::FactionId faction = world::owner_of(registry, request.payer);
        EXPECT_NE(faction, world::NoFaction);
        EXPECT_NE(faction, world::PlayerFaction);
        EXPECT_EQ(std::count(factions.begin(), factions.end(), faction), 0);
        factions.push_back(faction);
    }
}

namespace {

// Whether, from the headquarters on `site`, a worker can walk (around water) to an ore tile of
// `ore` on a node within AiBaseOreRadius.
bool walks_to(const world::Terrain& terrain, world::TileCoord site, world::TileType ore) {
    const world::BlockedFn water = [&](world::TileCoord tile) {
        return terrain.tile_at(tile) == world::TileType::Water;
    };
    for (const world::OreNode& node : terrain.nodes_near(site, world::AiBaseOreRadius)) {
        if (node.type != ore) {
            continue;
        }
        const int reach = static_cast<int>(node.radius * world::OreNodeShapeMax) + 1;
        for (int dy = -reach; dy <= reach; ++dy) {
            for (int dx = -reach; dx <= reach; ++dx) {
                const world::TileCoord tile{static_cast<int>(node.x) + dx, static_cast<int>(node.y) + dy};
                if (terrain.tile_at(tile) == ore && world::find_path(site, tile, water)) {
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

TEST(AiBaseSites, EveryBaseCanWalkToIronCopperAndCoalNearby) {
    for (const std::uint64_t seed : {1ull, 7ull, 42ull, 99ull, 2024ull}) {
        // Given
        const world::Terrain terrain(seed);

        // When
        const std::vector<world::TileCoord> sites = world::ai_base_sites(terrain, 3);

        // Then
        ASSERT_EQ(sites.size(), 3u) << "seed " << seed;
        for (const world::TileCoord site : sites) {
            for (const world::TileType ore :
                 {world::TileType::IronOre, world::TileType::CopperOre, world::TileType::Coal}) {
                EXPECT_TRUE(walks_to(terrain, site, ore))
                    << "seed " << seed << " site (" << site.x << ", " << site.y << ") ore " << static_cast<int>(ore);
            }
        }
    }
}
