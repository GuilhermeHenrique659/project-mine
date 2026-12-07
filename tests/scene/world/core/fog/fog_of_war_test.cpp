#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/fog/fog_save.hpp"

namespace {

constexpr world::FactionId Rival{2};

core::EntityId unit_at(core::Registry& registry, world::FactionId faction, world::WorldPoint point) {
    const core::EntityId id = registry.create("unit");
    registry.add(id, world::Position{point});
    world::set_owner(registry, id, faction);
    return id;
}

core::EntityId building_at(core::Registry& registry, world::FactionId faction, world::TileCoord tile,
                           world::TileSize size = {2, 2}) {
    const core::EntityId id = registry.create("building");
    registry.add(id, world::Building{world::BuildingType::Storage, tile, size});
    registry.add(id, world::Position{{tile.x + size.width / 2.0f, tile.y + size.height / 2.0f}});
    world::set_owner(registry, id, faction);
    return id;
}

} // namespace

TEST(FogOfWar, NegativeTilesFallInNegativeChunks) {
    // Given / When
    const world::ChunkCoord chunk = world::chunk_of({-1, world::ChunkSize});

    // Then
    EXPECT_EQ(chunk, (world::ChunkCoord{-1, 1}));
}

TEST(FogOfWar, AChunkWithNothingOfTheFactionIsUnknown) {
    // Given
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};

    // When
    fog.update(registry);

    // Then
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {3, 0}), world::ChunkVisibility::Unknown);
}

TEST(FogOfWar, AChunkWithAUnitIsVisibleOnlyToItsFaction) {
    // Given
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};

    // When
    fog.update(registry);

    // Then
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {0, 0}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(Rival, {0, 0}), world::ChunkVisibility::Unknown);
}

TEST(FogOfWar, AUnitSeesEveryChunkWithinItsSightRadius) {
    // Given
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{2};

    // When
    fog.update(registry);

    // Then
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {2, -2}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {-2, 2}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {3, 0}), world::ChunkVisibility::Unknown);
}

TEST(FogOfWar, ABuildingAcrossAChunkBorderMakesEveryChunkItCoversVisible) {
    // Given: a 2x2 building on the corner where four chunks meet
    core::Registry registry;
    building_at(registry, Rival, {world::ChunkSize - 1, world::ChunkSize - 1});
    world::FogOfWar fog{0};

    // When
    fog.update(registry);

    // Then
    EXPECT_EQ(fog.visibility(Rival, {0, 0}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(Rival, {1, 0}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(Rival, {0, 1}), world::ChunkVisibility::Visible);
    EXPECT_EQ(fog.visibility(Rival, {1, 1}), world::ChunkVisibility::Visible);
}

TEST(FogOfWar, AChunkLeftBehindBecomesExplored) {
    // Given
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);

    // When
    registry.get<world::Position>(scout)->point = {40.0f, 1.0f};
    fog.update(registry);

    // Then
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {0, 0}), world::ChunkVisibility::Explored);
    EXPECT_EQ(fog.visibility(world::PlayerFaction, {2, 0}), world::ChunkVisibility::Visible);
}

TEST(FogOfWar, AnExploredChunkRemembersBuildingsAsTheyWereWhenLeft) {
    // Given: the scout sees a rival construction site, then walks away
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId site = building_at(registry, Rival, {4, 4});
    registry.add(site, world::ConstructionSite{0.0f, 10.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {40.0f, 1.0f};
    fog.update(registry);

    // When: the site is finished, then destroyed, out of sight
    registry.remove<world::ConstructionSite>(site);
    registry.destroy(site);
    fog.update(registry);

    // Then: the player still remembers the site
    const auto& seen = fog.remembered(world::PlayerFaction, {0, 0});
    ASSERT_EQ(seen.size(), 1u);
    EXPECT_EQ(seen[0].id, site);
    EXPECT_EQ(seen[0].owner, Rival);
    EXPECT_TRUE(seen[0].site);
}

TEST(FogOfWar, SeeingAChunkAgainRefreshesWhatItRemembers) {
    // Given: the player remembers a rival building that is destroyed while out of sight
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId building = building_at(registry, Rival, {4, 4});
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {40.0f, 1.0f};
    fog.update(registry);
    registry.destroy(building);

    // When: the scout comes back and leaves again
    registry.get<world::Position>(scout)->point = {1.0f, 1.0f};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {40.0f, 1.0f};
    fog.update(registry);

    // Then
    EXPECT_TRUE(fog.remembered(world::PlayerFaction, {0, 0}).empty());
}

TEST(FogOfWar, ExploredChunksSurviveASave) {
    // Given: the player has been at chunk (0, 0) and the rival at (-1, 0)
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    unit_at(registry, Rival, {-1.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);

    // When
    std::vector<game::EntityRecord> records = world::fog_records(fog);
    records.push_back({"character", "someone", {}});
    world::FogOfWar loaded;
    world::restore_fog(loaded, records);

    // Then: what was seen is explored, the rest still unknown
    EXPECT_EQ(loaded.visibility(world::PlayerFaction, {0, 0}), world::ChunkVisibility::Explored);
    EXPECT_EQ(loaded.visibility(Rival, {-1, 0}), world::ChunkVisibility::Explored);
    EXPECT_EQ(loaded.visibility(world::PlayerFaction, {-1, 0}), world::ChunkVisibility::Unknown);
}

TEST(FogOfWar, AFactionSeesOnlyEntitiesOnItsVisibleChunks) {
    // Given: a rival unit next to the player's scout, another far away, and a rival
    // building reaching into the scout's chunk from the next one
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId near = unit_at(registry, Rival, {3.0f, 3.0f});
    const core::EntityId far = unit_at(registry, Rival, {100.0f, 3.0f});
    const core::EntityId building = building_at(registry, Rival, {world::ChunkSize - 1, 4});
    world::FogOfWar fog{0};

    // When
    fog.update(registry);

    // Then
    EXPECT_TRUE(fog.sees(registry, world::PlayerFaction, near));
    EXPECT_FALSE(fog.sees(registry, world::PlayerFaction, far));
    EXPECT_TRUE(fog.sees(registry, world::PlayerFaction, building));
}

TEST(FogOfWar, AFactionKnowsTheBuildingsItSeesOrRemembersOnly) {
    // Given: the scout saw a rival building at the origin and left; another rival building
    // stands where it never went
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId seen = building_at(registry, Rival, {4, 4});
    const core::EntityId never = building_at(registry, Rival, {100, 100});
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {40.0f, 1.0f};

    // When
    fog.update(registry);

    // Then
    EXPECT_TRUE(fog.knows(registry, world::PlayerFaction, seen));
    EXPECT_TRUE(fog.knows(registry, world::PlayerFaction, scout));
    EXPECT_FALSE(fog.knows(registry, world::PlayerFaction, never));
}

TEST(FogOfWar, TheNearestUnknownChunkIsTheClosestRingNotSkipped) {
    // Given: the player has seen the chunks (0, 0) and (1, 0)
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    unit_at(registry, world::PlayerFaction, {20.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    // Every chunk of the first ring around (0, 0) but (-1, -1) is skipped
    std::vector<world::TileCoord> skip;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            if (!(x == -1 && y == -1)) {
                skip.push_back({x * world::ChunkSize, y * world::ChunkSize});
            }
        }
    }

    // When
    const auto nearest = fog.nearest_unknown(world::PlayerFaction, {8, 8}, skip, 4);
    const auto none = fog.nearest_unknown(world::PlayerFaction, {8, 8}, {}, 0);

    // Then: the centre of chunk (-1, -1); nothing within 0 rings, the start chunk is known
    ASSERT_TRUE(nearest.has_value());
    EXPECT_EQ(*nearest, (world::TileCoord{-world::ChunkSize / 2, -world::ChunkSize / 2}));
    EXPECT_FALSE(none.has_value());
}
