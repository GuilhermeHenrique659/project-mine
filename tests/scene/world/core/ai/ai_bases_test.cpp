#include <gtest/gtest.h>

#include <algorithm>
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
#include "scene/world/core/terrain/terrain.hpp"

TEST(AiBaseSites, EachHeadquartersIsCentredOnAnAiStartAreaAndStandsOnGrass) {
    const world::TileSize size = world::find_construction(world::BuildingType::Headquarters)->size;
    for (const std::uint64_t seed : {1ull, 7ull, 42ull, 2024ull}) {
        // Given
        const world::Terrain terrain(seed);

        // When
        const std::vector<world::TileCoord> sites = world::ai_base_sites(terrain, world::AiBaseCount);

        // Then
        ASSERT_EQ(sites.size(), static_cast<std::size_t>(world::AiBaseCount));
        for (std::size_t i = 0; i < sites.size(); ++i) {
            const world::TileCoord area = terrain.start_areas()[i + 1];
            EXPECT_EQ(sites[i].x + size.width / 2, area.x);
            EXPECT_EQ(sites[i].y + size.height / 2, area.y);
            for (const world::TileCoord tile :
                 world::footprint_tiles(world::Building{world::BuildingType::Headquarters, sites[i], size})) {
                EXPECT_EQ(terrain.tile_at(tile), world::TileType::Grass) << "seed " << seed;
            }
        }
    }
}

TEST(AiBaseSites, NeverMoreBasesThanAiStartAreas) {
    // Given
    const world::Terrain terrain(5);

    // When
    const auto sites = world::ai_base_sites(terrain, 10);

    // Then
    EXPECT_EQ(sites.size(), static_cast<std::size_t>(world::StartAreaCount - 1));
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
