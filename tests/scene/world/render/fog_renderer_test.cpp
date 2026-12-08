#include <gtest/gtest.h>

#include <algorithm>

#include "core/registry.hpp"
#include "scene/world/core/camera.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/render/entity_renderer.hpp"
#include "scene/world/render/fog_renderer.hpp"
#include "support/fake_canvas.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};
constexpr world::FactionId Rival{2};

core::EntityId unit_at(core::Registry& registry, world::FactionId faction, world::WorldPoint point,
                       const char* label = "unit") {
    const core::EntityId id = registry.create(label);
    registry.add(id, world::Position{point});
    world::set_owner(registry, id, faction);
    return id;
}

bool has_text(const FakeCanvas& canvas, const std::string& text) {
    return std::any_of(canvas.texts.begin(), canvas.texts.end(),
                       [&](const DrawnText& drawn) { return drawn.text == text; });
}

int opaque_black_triangles(const FakeCanvas& canvas) {
    return static_cast<int>(std::count_if(
        canvas.triangles.begin(), canvas.triangles.end(), [](const FilledTriangle& t) {
            return t.color.r == 0 && t.color.g == 0 && t.color.b == 0 && t.color.a == 255;
        }));
}

} // namespace

TEST(FogRenderer, TheChunksAroundAViewerThatSeesNothingAreHiddenInBlack) {
    // Given: the player has never seen anything
    const world::FogOfWar fog{0};
    const world::Camera camera;
    const scene::world::FogRenderer renderer(fog, camera, world::PlayerFaction);
    FakeCanvas canvas;

    // When
    renderer.draw(canvas, Screen);

    // Then
    EXPECT_GT(opaque_black_triangles(canvas), 0);
}

TEST(FogRenderer, AVisibleChunkIsNotCovered) {
    // Given: the player stands at the camera's centre, zoomed in on its own chunk
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {8.0f, 8.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    world::Camera camera;
    camera.center = {8.0f, 8.0f};
    const scene::world::FogRenderer renderer(fog, camera, world::PlayerFaction);
    FakeCanvas canvas;

    // When: a screen small enough to show only that chunk
    renderer.draw(canvas, {64.0f, 32.0f});

    // Then
    EXPECT_TRUE(canvas.triangles.empty());
}

TEST(FogRenderer, AnExploredChunkShowsTheBuildingsRememberedThere) {
    // Given: the player saw a rival storage at the origin, then left
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId storage = registry.create("Storage");
    registry.add(storage, world::Building{world::BuildingType::Storage, {2, 2}, {2, 2}});
    registry.add(storage, world::Position{{3.0f, 3.0f}});
    world::set_owner(registry, storage, Rival);
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {100.0f, 1.0f};
    fog.update(registry);
    registry.destroy(storage);
    const world::Camera camera;
    const scene::world::FogRenderer renderer(fog, camera, world::PlayerFaction);
    FakeCanvas canvas;

    // When
    renderer.draw(canvas, Screen);

    // Then
    EXPECT_TRUE(has_text(canvas, "Storage"));
}

TEST(EntityRenderer, EntitiesOutsideTheViewersVisibleChunksAreNotDrawn) {
    // Given: a rival next to the player and one in a chunk the player does not see
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f}, "Me");
    unit_at(registry, Rival, {2.0f, 2.0f}, "Near");
    unit_at(registry, Rival, {-2.0f, 2.0f}, "Hidden");
    world::FogOfWar fog{0};
    fog.update(registry);
    const world::Camera camera;
    scene::world::EntityRenderer renderer(registry, camera);
    renderer.set_viewer(world::PlayerFaction);
    renderer.set_fog(fog);
    FakeCanvas canvas;

    // When
    renderer.draw(canvas, Screen);

    // Then
    EXPECT_TRUE(has_text(canvas, "Near"));
    EXPECT_FALSE(has_text(canvas, "Hidden"));
}
