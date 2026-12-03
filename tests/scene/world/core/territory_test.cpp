#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/territory.hpp"

namespace {

constexpr world::FactionId Rival{2};

// A finished building of `faction` on `tile` claiming `radius` tiles around its middle.
core::EntityId claimant(core::Registry& registry, world::FactionId faction, world::TileCoord tile,
                        int radius, world::TileSize size = {3, 3}) {
    const core::EntityId id = registry.create("building");
    registry.add(id, world::Building{world::BuildingType::Storage, tile, size});
    registry.add(id, world::TerritoryClaim{radius});
    world::set_owner(registry, id, faction);
    return id;
}

} // namespace

TEST(Territory, ABuildingClaimsTheSquareAroundItsMiddleTile) {
    // Given: a 3x3 building whose middle tile is (11, 11), radius 4
    core::Registry registry;
    claimant(registry, world::PlayerFaction, {10, 10}, 4);

    // When / Then: 9 tiles wide, from 7 to 15
    EXPECT_EQ(world::claimant_at(registry, {7, 11}), world::PlayerFaction);
    EXPECT_EQ(world::claimant_at(registry, {15, 15}), world::PlayerFaction);
    EXPECT_EQ(world::claimant_at(registry, {6, 11}), world::NoFaction);
    EXPECT_EQ(world::claimant_at(registry, {11, 16}), world::NoFaction);
}

TEST(Territory, ABuildingBiggerThanItsRadiusStillClaimsItsFootprint) {
    // Given: a 10x10 building with radius 1
    core::Registry registry;
    claimant(registry, world::PlayerFaction, {0, 0}, 1, {10, 10});

    // When / Then
    EXPECT_EQ(world::claimant_at(registry, {0, 0}), world::PlayerFaction);
    EXPECT_EQ(world::claimant_at(registry, {9, 9}), world::PlayerFaction);
}

TEST(Territory, AConstructionSiteClaimsNothingUntilFinished) {
    // Given
    core::Registry registry;
    const core::EntityId id = claimant(registry, world::PlayerFaction, {10, 10}, 4);
    registry.add(id, world::ConstructionSite{0.0f, 10.0f});

    // When
    const world::FactionId while_building = world::claimant_at(registry, {11, 11});
    registry.remove<world::ConstructionSite>(id);

    // Then
    EXPECT_EQ(while_building, world::NoFaction);
    EXPECT_EQ(world::claimant_at(registry, {11, 11}), world::PlayerFaction);
}

TEST(Territory, ABuildingOfNoFactionClaimsNothing) {
    // Given
    core::Registry registry;
    claimant(registry, world::NoFaction, {10, 10}, 4);

    // When / Then
    EXPECT_EQ(world::claimant_at(registry, {11, 11}), world::NoFaction);
}

TEST(Territory, TheFirstClaimantKeepsAnOverlap) {
    // Given: two overlapping claims, the player's first
    core::Registry registry;
    claimant(registry, world::PlayerFaction, {10, 10}, 4);
    claimant(registry, Rival, {16, 10}, 4);

    // When / Then: x = 14 is in both squares; x = 20 only in the rival's
    EXPECT_EQ(world::claimant_at(registry, {14, 11}), world::PlayerFaction);
    EXPECT_EQ(world::claimant_at(registry, {20, 11}), Rival);
}

TEST(Territory, ADestroyedBuildingReleasesItsTilesToTheOverlappingClaim) {
    // Given: tracked registry, the player's claim first and the rival's overlapping it
    core::Registry registry;
    world::track_buildings(registry);
    const core::EntityId first = claimant(registry, world::PlayerFaction, {10, 10}, 4);
    claimant(registry, Rival, {16, 10}, 4);
    const world::FactionId before = world::claimant_at(registry, {14, 11});

    // When
    registry.destroy(first);

    // Then
    EXPECT_EQ(before, world::PlayerFaction);
    EXPECT_EQ(world::claimant_at(registry, {14, 11}), Rival);
    EXPECT_EQ(world::claimant_at(registry, {8, 11}), world::NoFaction);
}

TEST(Territory, ABuildingFinishedLaterDoesNotTakeTilesFromAnEarlierOne) {
    // Given: the rival's building exists first but is still being built when the player's
    // (a later entity) is already finished
    core::Registry registry;
    world::track_buildings(registry);
    const core::EntityId early = claimant(registry, Rival, {10, 10}, 4);
    registry.add(early, world::ConstructionSite{0.0f, 10.0f});
    claimant(registry, world::PlayerFaction, {14, 10}, 4);

    // When
    registry.remove<world::ConstructionSite>(early);

    // Then: ids give the order, so the earlier one wins the overlap
    EXPECT_EQ(world::claimant_at(registry, {13, 11}), Rival);
}
