#pragma once

#include <functional>
#include <optional>
#include <utility>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/terrain/terrain.hpp"
#include "scene/world/render/renderer.hpp"

namespace scene::world {

// Where the map puts the world: the chunks `viewer` knows (plus a margin of one chunk),
// scaled to fit the screen top-down (world x to the right, world y down). Empty when the
// viewer knows no chunk.
class MapLayout {
public:
    static std::optional<MapLayout> fit(const ::world::FogOfWar& fog, ::world::FactionId viewer,
                                        ui::Size screen);

    ::world::ChunkCoord first() const { return first_; }
    ::world::ChunkCoord last() const { return last_; }
    // Screen rectangle of a world area starting at `from`, `width` x `height` tiles.
    ui::Rect area(::world::WorldPoint from, float width, float height) const;
    ui::Point to_screen(::world::WorldPoint point) const;

private:
    ::world::ChunkCoord first_{};
    ::world::ChunkCoord last_{};
    ui::Point origin_{}; // screen position of the first chunk's corner
    float scale_ = 1.0f; // screen pixels per tile
};

// The full-screen map (M): the world as `viewer` knows it, by chunks of its fog of war.
// A chunk it never saw is black; an explored one shows its terrain dimmed and the
// buildings remembered there; a visible one shows its terrain and what stands there now.
// The player (`player()`) is drawn in white on top. Shown while `is_open()`.
class WorldMap : public Renderer {
public:
    WorldMap(const core::Registry& registry, const ::world::Terrain& terrain,
             const ::world::FogOfWar& fog, ::world::FactionId viewer,
             std::function<bool()> is_open, std::function<core::EntityId()> player)
        : registry_(registry), terrain_(terrain), fog_(fog), viewer_(viewer),
          is_open_(std::move(is_open)), player_(std::move(player)) {}

    bool visible() const override { return is_open_(); }
    // The map covers the screen: nothing below it gets the mouse.
    bool captures_pointer(ui::Point) const override { return true; }
    void draw(ui::Canvas& canvas, ui::Size screen) const override;

private:
    void draw_terrain(ui::Canvas& canvas, const MapLayout& layout) const;
    void draw_buildings(ui::Canvas& canvas, const MapLayout& layout) const;
    void draw_units(ui::Canvas& canvas, const MapLayout& layout) const;

    const core::Registry& registry_;
    const ::world::Terrain& terrain_;
    const ::world::FogOfWar& fog_;
    ::world::FactionId viewer_;
    std::function<bool()> is_open_;
    std::function<core::EntityId()> player_;
};

} // namespace scene::world
