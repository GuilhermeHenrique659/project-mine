#include <gtest/gtest.h>

#include <algorithm>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/terrain/terrain.hpp"
#include "scene/world/render/faction_color.hpp"
#include "scene/world/render/world_map.hpp"
#include "support/fake_canvas.hpp"

namespace {

constexpr ui::Size Screen{1280.0f, 720.0f};
constexpr world::FactionId Rival{2};

core::EntityId unit_at(core::Registry& registry, world::FactionId faction, world::WorldPoint point) {
    const core::EntityId id = registry.create("unit");
    registry.add(id, world::Position{point});
    world::set_owner(registry, id, faction);
    return id;
}

scene::world::WorldMap open_map(const core::Registry& registry, const world::Terrain& terrain,
                                const world::FogOfWar& fog) {
    return scene::world::WorldMap(registry, terrain, fog, world::PlayerFaction,
                                  [] { return true; }, [] { return core::EntityId{0}; });
}

// The colour the map fills the first terrain cell of `chunk` with.
std::optional<ui::Color> cell_color(const FakeCanvas& canvas, const scene::world::MapLayout& layout,
                                    world::ChunkCoord chunk) {
    const float size = static_cast<float>(world::ChunkSize);
    const ui::Point corner = layout.to_screen({chunk.x * size, chunk.y * size});
    for (const FilledRect& fill : canvas.fills) {
        if (fill.rect.x == corner.x && fill.rect.y == corner.y &&
            fill.rect.width < Screen.width / 2.0f) {
            return fill.color;
        }
    }
    return std::nullopt;
}

int brightness(ui::Color color) { return color.r + color.g + color.b; }

bool has_fill_of(const FakeCanvas& canvas, ui::Rect area, ui::Color color) {
    return std::any_of(canvas.fills.begin(), canvas.fills.end(), [&](const FilledRect& fill) {
        return fill.color.r == color.r && fill.color.g == color.g && fill.color.b == color.b &&
               area.contains({fill.rect.x + fill.rect.width / 2.0f,
                              fill.rect.y + fill.rect.height / 2.0f});
    });
}

} // namespace

TEST(MapLayout, FitsTheKnownChunksAndAMarginOnScreen) {
    // Given: the player has seen chunk (0, 0) and chunk (3, 0)
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {3 * 16.0f + 1.0f, 1.0f};
    fog.update(registry);

    // When
    const auto layout = scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);

    // Then: one chunk of margin around them, all of it on screen
    ASSERT_TRUE(layout.has_value());
    EXPECT_EQ(layout->first(), (world::ChunkCoord{-1, -1}));
    EXPECT_EQ(layout->last(), (world::ChunkCoord{4, 1}));
    const ui::Point top_left = layout->to_screen({-16.0f, -16.0f});
    const ui::Point bottom_right = layout->to_screen({5 * 16.0f, 2 * 16.0f});
    EXPECT_GE(top_left.x, 0.0f);
    EXPECT_GE(top_left.y, 0.0f);
    EXPECT_LE(bottom_right.x, Screen.width);
    EXPECT_LE(bottom_right.y, Screen.height);
}

TEST(MapLayout, AViewerThatKnowsNothingHasNoMap) {
    // Given
    const world::FogOfWar fog{0};

    // When
    const auto layout = scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);

    // Then
    EXPECT_FALSE(layout.has_value());
}

TEST(WorldMap, AnUnseenChunkInsideTheMapIsBlack) {
    // Given: the player has seen chunk (0, 0) only; (-1, 0) is in the margin
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    const world::Terrain terrain(1);
    const auto map = open_map(registry, terrain, fog);
    const auto layout = *scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);
    FakeCanvas canvas;

    // When
    map.draw(canvas, Screen);

    // Then
    const auto unseen = cell_color(canvas, layout, {-1, 0});
    ASSERT_TRUE(unseen.has_value());
    EXPECT_EQ(brightness(*unseen), 0);
    const auto seen = cell_color(canvas, layout, {0, 0});
    ASSERT_TRUE(seen.has_value());
    EXPECT_GT(brightness(*seen), 0);
}

TEST(WorldMap, AnExploredChunkIsDarkerThanWhenItWasVisible) {
    // Given: the player stands on chunk (0, 0)
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    world::FogOfWar fog{0};
    fog.update(registry);
    const world::Terrain terrain(1);
    const auto map = open_map(registry, terrain, fog);
    FakeCanvas visible;
    map.draw(visible, Screen);
    const auto visible_layout = *scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);

    // When: it walks away, so chunk (0, 0) is only explored
    registry.get<world::Position>(scout)->point = {-15.0f, 1.0f};
    fog.update(registry);
    FakeCanvas explored;
    map.draw(explored, Screen);
    const auto explored_layout = *scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);

    // Then
    const auto live = cell_color(visible, visible_layout, {0, 0});
    const auto remembered = cell_color(explored, explored_layout, {0, 0});
    ASSERT_TRUE(live.has_value());
    ASSERT_TRUE(remembered.has_value());
    EXPECT_LT(brightness(*remembered), brightness(*live));
}

TEST(WorldMap, ShowsARememberedBuildingButNotAUnitOnAnExploredChunk) {
    // Given: the player saw a rival storage and a rival soldier at the origin, then left
    core::Registry registry;
    const core::EntityId scout = unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    const core::EntityId storage = registry.create("Storage");
    registry.add(storage, world::Building{world::BuildingType::Storage, {4, 4}, {2, 2}});
    registry.add(storage, world::Position{{5.0f, 5.0f}});
    world::set_owner(registry, storage, Rival);
    unit_at(registry, Rival, {10.5f, 10.5f});
    world::FogOfWar fog{0};
    fog.update(registry);
    registry.get<world::Position>(scout)->point = {-15.0f, 1.0f};
    fog.update(registry);
    const world::Terrain terrain(1);
    const auto map = open_map(registry, terrain, fog);
    const auto layout = *scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);
    FakeCanvas canvas;

    // When
    map.draw(canvas, Screen);

    // Then
    const ui::Color rival = scene::world::faction_color(Rival, world::PlayerFaction);
    EXPECT_TRUE(has_fill_of(canvas, layout.area({4.0f, 4.0f}, 2.0f, 2.0f), rival));
    EXPECT_FALSE(has_fill_of(canvas, layout.area({10.0f, 10.0f}, 1.0f, 1.0f), rival));
}

TEST(WorldMap, ShowsAUnitOnAVisibleChunk) {
    // Given: a rival soldier next to the player
    core::Registry registry;
    unit_at(registry, world::PlayerFaction, {1.0f, 1.0f});
    unit_at(registry, Rival, {10.5f, 10.5f});
    world::FogOfWar fog{0};
    fog.update(registry);
    const world::Terrain terrain(1);
    const auto map = open_map(registry, terrain, fog);
    const auto layout = *scene::world::MapLayout::fit(fog, world::PlayerFaction, Screen);
    FakeCanvas canvas;

    // When
    map.draw(canvas, Screen);

    // Then
    const ui::Color rival = scene::world::faction_color(Rival, world::PlayerFaction);
    EXPECT_TRUE(has_fill_of(canvas, layout.area({10.0f, 10.0f}, 1.0f, 1.0f), rival));
}
