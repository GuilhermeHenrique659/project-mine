#include <gtest/gtest.h>

#include <cmath>

#include "core/registry.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/ai/threat_map.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::FactionId Rival{2};
constexpr world::TileCoord Home{0, 0};

struct Scene {
    core::Registry registry;
    world::Terrain terrain{7};
    world::ThreatMap threats;

    Scene() {
        world::track_buildings(registry);
        const core::EntityId hq = registry.create("Headquarters");
        registry.add(hq, world::Building{world::BuildingType::Headquarters, {-2, -2}, {5, 5}});
        world::set_owner(registry, hq, Rival);
    }

    float score(world::TileCoord site) const {
        return world::site_score({registry, threats, Rival, Home}, site, world::AiPersonality{});
    }
};

} // namespace

TEST(SiteScore, ANearerSiteScoresHigher) {
    // Given
    const Scene scene;

    // When
    const float near = scene.score({20, 0});
    const float far = scene.score({80, 0});

    // Then
    EXPECT_GT(near, far);
}

TEST(SiteScore, AnEnemyArmyNearbyLowersTheScore) {
    // Given: three player soldiers on one of two equally far sites
    Scene scene;
    for (int i = 0; i < 3; ++i) {
        world::set_owner(scene.registry, world::spawn_soldier(scene.registry, "Soldier", {40.5f, 0.5f}),
                         world::PlayerFaction);
    }
    scene.threats.rebuild(scene.registry);

    // When
    const float guarded = scene.score({40, 0});
    const float free = scene.score({0, 40});

    // Then
    EXPECT_LT(guarded, free);
}

TEST(SiteScore, ASiteBesideAnotherFactionsBuildingScoresLower) {
    // Given: a player's mine next to one of two equally far sites; the rival's own beside the other
    Scene scene;
    const core::EntityId theirs = scene.registry.create("Mine");
    scene.registry.add(theirs, world::Building{world::BuildingType::Mine, {44, 0}, {2, 2}});
    world::set_owner(scene.registry, theirs, world::PlayerFaction);
    const core::EntityId own = scene.registry.create("Mine");
    scene.registry.add(own, world::Building{world::BuildingType::Mine, {0, 44}, {2, 2}});
    world::set_owner(scene.registry, own, Rival);

    // When
    const float contested = scene.score({40, 0});
    const float uncontested = scene.score({0, 40});

    // Then
    EXPECT_LT(contested, uncontested);
}
