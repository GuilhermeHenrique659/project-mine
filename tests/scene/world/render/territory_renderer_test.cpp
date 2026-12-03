#include <gtest/gtest.h>

#include <algorithm>

#include "core/registry.hpp"
#include "scene/world/core/camera.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/render/faction_color.hpp"
#include "scene/world/render/territory_renderer.hpp"
#include "support/fake_canvas.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};
constexpr world::FactionId Rival{2};

// A finished 1x1 building of `faction` on tile (0, 0), at the camera's centre, claiming `radius`.
void claim_around_origin(core::Registry& registry, world::FactionId faction, int radius) {
    const core::EntityId id = registry.create("building");
    registry.add(id, world::Building{world::BuildingType::Storage, {0, 0}, {1, 1}});
    registry.add(id, world::TerritoryClaim{radius});
    world::set_owner(registry, id, faction);
}

// Triangles drawn in the (translucent) colour of `faction`, as the border lines are.
int triangles_of(const FakeCanvas& canvas, ui::Color color) {
    return static_cast<int>(std::count_if(canvas.triangles.begin(), canvas.triangles.end(),
                                          [&](const FilledTriangle& t) {
                                              return t.color.r == color.r && t.color.g == color.g &&
                                                     t.color.b == color.b && t.color.a > 100;
                                          }));
}

} // namespace

TEST(TerritoryRenderer, OnlyTheOutlineOfTheClaimedAreaGetsABorder) {
    // Given: a rival claim of 3x3 tiles
    core::Registry registry;
    world::track_buildings(registry);
    claim_around_origin(registry, Rival, 1);
    const world::Camera camera;
    const scene::world::TerritoryRenderer renderer(registry, camera, world::PlayerFaction);
    FakeCanvas canvas;

    // When
    renderer.draw(canvas, Screen);

    // Then: the outline is 12 tile edges of two triangles each, none inside the area
    const ui::Color rival = scene::world::faction_color(Rival, world::PlayerFaction);
    EXPECT_EQ(triangles_of(canvas, rival), 24);
}

TEST(TerritoryRenderer, NothingIsDrawnWithoutClaims) {
    // Given
    core::Registry registry;
    const world::Camera camera;
    const scene::world::TerritoryRenderer renderer(registry, camera, world::PlayerFaction);
    FakeCanvas canvas;

    // When
    renderer.draw(canvas, Screen);

    // Then
    EXPECT_TRUE(canvas.triangles.empty());
}
