#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/aiming.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"

namespace {

constexpr world::FactionId Us{1};
constexpr world::FactionId Them{2};

const world::AimedWeaponStats Handgun = world::aimed_weapon_stats(world::PlayerWeapon::Handgun);
const world::AimedWeaponStats Shotgun = world::aimed_weapon_stats(world::PlayerWeapon::Shotgun);

// Aiming along world +x from the origin.
constexpr world::WorldPoint East{1.0f, 0.0f};

struct Fixture {
    Fixture() {
        world::track_buildings(registry);
        shooter = body({0.0f, 0.0f}, Us);
    }

    core::EntityId body(world::WorldPoint at, world::FactionId faction) {
        const core::EntityId id = registry.create("Body");
        registry.add(id, world::Position{at});
        registry.add(id, world::Character{});
        registry.add(id, world::Health{});
        world::set_owner(registry, id, faction);
        return id;
    }

    std::vector<core::EntityId> hits(world::WorldPoint direction,
                                     const world::AimedWeaponStats& weapon) const {
        std::vector<core::EntityId> targets;
        for (const world::Pellet& pellet : world::trace_pellets(registry, shooter, direction, weapon)) {
            if (pellet.target != 0) {
                targets.push_back(pellet.target);
            }
        }
        return targets;
    }

    core::Registry registry;
    core::EntityId shooter = 0;
};

long count_of(const std::vector<core::EntityId>& ids, core::EntityId id) {
    return std::count(ids.begin(), ids.end(), id);
}

} // namespace

TEST(Aiming, AHandgunShotStopsAtTheFirstEnemyOnItsLine) {
    // Given: two enemies in a row along the aim
    Fixture f;
    const core::EntityId near = f.body({2.0f, 0.0f}, Them);
    const core::EntityId far = f.body({4.0f, 0.0f}, Them);

    // When
    const auto pellets = world::trace_pellets(f.registry, f.shooter, East, Handgun);

    // Then
    ASSERT_EQ(pellets.size(), 1u);
    EXPECT_EQ(pellets[0].target, near);
    EXPECT_NE(pellets[0].target, far);
    EXPECT_LT(pellets[0].end.x, 2.0f);
}

TEST(Aiming, AShotThatHitsNothingEndsAtTheWeaponRange) {
    // Given: an enemy beside the line, not on it
    Fixture f;
    f.body({2.0f, 1.5f}, Them);

    // When
    const auto pellets = world::trace_pellets(f.registry, f.shooter, {3.0f, 0.0f}, Handgun);

    // Then
    ASSERT_EQ(pellets.size(), 1u);
    EXPECT_EQ(pellets[0].target, 0u);
    EXPECT_NEAR(pellets[0].end.x, Handgun.range, 0.01f);
    EXPECT_NEAR(pellets[0].end.y, 0.0f, 0.01f);
}

TEST(Aiming, AShotgunSpreadsItsPelletsOverACone) {
    // Given: two enemies 2 tiles away, 15 degrees either side of the aim
    Fixture f;
    const float angle = 15.0f * 3.14159265f / 180.0f;
    const core::EntityId left = f.body({2.0f * std::cos(angle), -2.0f * std::sin(angle)}, Them);
    const core::EntityId right = f.body({2.0f * std::cos(angle), 2.0f * std::sin(angle)}, Them);

    // When
    const auto handgun = f.hits(East, Handgun);
    const auto shotgun = f.hits(East, Shotgun);

    // Then
    EXPECT_TRUE(handgun.empty());
    EXPECT_GE(count_of(shotgun, left), 1);
    EXPECT_GE(count_of(shotgun, right), 1);
}

TEST(Aiming, AShotgunHitsHarderUpCloseThanAtTheEdgeOfItsRange) {
    // Given
    Fixture f;
    const core::EntityId close = f.body({1.0f, 0.0f}, Them);
    Fixture g;
    const core::EntityId distant = g.body({Shotgun.range - 0.5f, 0.0f}, Them);

    // When
    const auto close_hits = f.hits(East, Shotgun);
    const auto distant_hits = g.hits(East, Shotgun);

    // Then
    EXPECT_GT(count_of(close_hits, close), count_of(distant_hits, distant));
    EXPECT_GE(count_of(distant_hits, distant), 1);
}

TEST(Aiming, AShotgunDoesNotReachPastItsRange) {
    // Given
    Fixture f;
    f.body({Shotgun.range + 0.5f, 0.0f}, Them);

    // When / Then
    EXPECT_TRUE(f.hits(East, Shotgun).empty());
}

TEST(Aiming, ShotsPassThroughTheShootersOwnSide) {
    // Given: an ally in front of an enemy
    Fixture f;
    const core::EntityId ally = f.body({2.0f, 0.0f}, Us);
    const core::EntityId enemy = f.body({4.0f, 0.0f}, Them);

    // When
    const auto targets = f.hits(East, Handgun);

    // Then
    EXPECT_EQ(count_of(targets, ally), 0);
    EXPECT_EQ(count_of(targets, enemy), 1);
}

TEST(Aiming, ShotsHitTheShootersOwnTrainingTarget) {
    // Given
    Fixture f;
    const core::EntityId target = world::spawn_building(f.registry, "Training Target");
    world::make_building(f.registry, target,
                         *world::find_construction(world::BuildingType::TrainingTarget), {3, 0});
    world::set_owner(f.registry, target, Us);

    // When
    const auto targets = f.hits({1.0f, 0.15f}, Handgun);

    // Then
    EXPECT_EQ(count_of(targets, target), 1);
}

TEST(Aiming, AnEnemyBuildingStopsTheShot) {
    // Given: an enemy building between the shooter and an enemy behind it
    Fixture f;
    const core::EntityId building = world::spawn_building(f.registry, "Training Target");
    world::make_building(f.registry, building,
                         *world::find_construction(world::BuildingType::TrainingTarget), {2, 0});
    world::set_owner(f.registry, building, Them);
    const core::EntityId behind = f.body({5.0f, 0.5f}, Them);

    // When
    const auto targets = f.hits({1.0f, 0.1f}, Handgun);

    // Then
    EXPECT_EQ(count_of(targets, building), 1);
    EXPECT_EQ(count_of(targets, behind), 0);
}

TEST(Aiming, ADodgingBodyCannotBeHit) {
    // Given: an enemy in the middle of a dodge, in front of another
    Fixture f;
    const core::EntityId dodging = f.body({2.0f, 0.0f}, Them);
    f.registry.add(dodging, world::Dodger{world::DodgeDuration, {0.0f, 1.0f}});
    const core::EntityId behind = f.body({4.0f, 0.0f}, Them);

    // When
    const auto targets = f.hits(East, Handgun);

    // Then
    EXPECT_EQ(count_of(targets, dodging), 0);
    EXPECT_EQ(count_of(targets, behind), 1);
}

namespace {

// Gives the fixture's shooter the Mobile Artillery's gun (20 tiles, not within 6, 2-tile blast).
void mount_artillery(Fixture& f) {
    f.registry.add(f.shooter, world::MountedWeapon{world::ArtilleryGun});
}

bool contains(const std::vector<core::EntityId>& ids, core::EntityId id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

} // namespace

TEST(Aiming, TheBlastPreviewLandsOnTheTargetUnderTheAimAndListsWhatItCatches) {
    // Given: a target in range, one of ours beside it and an enemy beyond the blast
    Fixture f;
    mount_artillery(f);
    const core::EntityId target = f.body({10.5f, 0.5f}, Them);
    const core::EntityId beside = f.body({11.5f, 0.5f}, Us);
    const core::EntityId beyond = f.body({10.5f + world::ArtilleryGun.blast_radius + 1.0f, 0.5f}, Them);

    // When: aimed at a corner of the target's tile
    const auto blast = world::blast_preview(f.registry, f.shooter, {10.1f, 0.9f});

    // Then
    ASSERT_TRUE(blast.has_value());
    EXPECT_TRUE(blast->fires);
    EXPECT_FLOAT_EQ(blast->centre.x, 10.5f);
    EXPECT_FLOAT_EQ(blast->radius, world::ArtilleryGun.blast_radius);
    EXPECT_TRUE(contains(blast->caught, target));
    EXPECT_TRUE(contains(blast->caught, beside));
    EXPECT_FALSE(contains(blast->caught, beyond));
}

TEST(Aiming, TheBlastPreviewDoesNotFireOutOfRangeTooCloseOrWithoutATarget) {
    // Given
    Fixture f;
    mount_artillery(f);
    f.body({world::ArtilleryGun.range + 2.5f, 0.5f}, Them);
    f.body({world::ArtilleryGun.min_range - 2.5f, 0.5f}, Them);
    const float far = world::ArtilleryGun.range + 2.5f;
    const float near = world::ArtilleryGun.min_range - 2.5f;

    // When
    const auto too_far = world::blast_preview(f.registry, f.shooter, {far, 0.5f});
    const auto too_close = world::blast_preview(f.registry, f.shooter, {near, 0.5f});
    const auto empty = world::blast_preview(f.registry, f.shooter, {10.5f, 5.5f});

    // Then
    ASSERT_TRUE(too_far && too_close && empty);
    EXPECT_FALSE(too_far->fires);
    EXPECT_FALSE(too_close->fires);
    EXPECT_FALSE(empty->fires);
    EXPECT_FLOAT_EQ(empty->centre.y, 5.5f);
}

TEST(Aiming, AWeaponWithoutABlastHasNoBlastPreview) {
    // Given: the tank's cannon
    Fixture f;
    f.registry.add(f.shooter, world::MountedWeapon{world::TankCannon});

    // When / Then
    EXPECT_FALSE(world::blast_preview(f.registry, f.shooter, {3.5f, 0.5f}).has_value());
}

TEST(Aiming, AShotPassingOverAVehiclesHullHitsItAwayFromItsCentre) {
    // Given: an enemy tank whose centre is 0.8 tiles off the line of fire
    Fixture f;
    const core::EntityId tank = world::spawn_battle_tank(f.registry, "Tank", {4.0f, 0.8f});
    world::set_owner(f.registry, tank, Them);

    // When
    const auto targets = f.hits(East, Handgun);

    // Then: the hull reaches the line (a character that far off would be missed)
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0], tank);
}
