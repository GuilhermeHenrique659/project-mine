#include "scene/world/render/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>

#include "scene/world/core/isometric.hpp"
#include "graphics/sprite.hpp"
#include "scene/world/render/visible_tiles.hpp"

namespace scene::world {

namespace {

ui::Point to_point(::world::ScreenPoint point) { return {point.x, point.y}; }

} // namespace

ui::Color tile_color(::world::TileType type) {
    switch (type) {
    case ::world::TileType::Water: return WaterColor;
    case ::world::TileType::IronOre: return IronOreColor;
    case ::world::TileType::CopperOre: return CopperOreColor;
    case ::world::TileType::Coal: return CoalColor;
    case ::world::TileType::CrudeOil: return CrudeOilColor;
    case ::world::TileType::Grass: break;
    }
    return GrassColor;
}

void TerrainRenderer::draw(ui::Canvas& canvas, ui::Size screen) const {
    const ::world::IsoProjection projection = camera_.projection(screen.width, screen.height);
    const float seconds = clock_ ? clock_() : 0.0f;

    const TileRange range = visible_tiles(projection, screen);

    for (int y = range.first_y; y <= range.last_y; ++y) {
        for (int x = range.first_x; x <= range.last_x; ++x) {
            const ::world::TileCoord tile{x, y};
            const ::world::TileType type = terrain_.tile_at(tile);
            const ::world::TileCorners diamond = projection.tile_corners(tile);

            // The sprite covers the whole diamond: the colour is only for tiles without one.
            if (const auto frame = sprites_.tile(type, tile, seconds)) {
                const ui::Rect dest{diamond.left.x, diamond.top.y,
                                    diamond.right.x - diamond.left.x,
                                    diamond.bottom.y - diamond.top.y};
                if (graphics::draw_frame(canvas, *frame, dest)) {
                    continue;
                }
            }
            const ui::Color color = tile_color(type);
            canvas.fill_triangle(to_point(diamond.top), to_point(diamond.left),
                                 to_point(diamond.bottom), color);
            canvas.fill_triangle(to_point(diamond.top), to_point(diamond.bottom),
                                 to_point(diamond.right), color);
        }
    }
}

} // namespace scene::world
