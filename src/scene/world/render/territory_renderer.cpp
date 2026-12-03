#include "scene/world/render/territory_renderer.hpp"

#include <array>

#include "scene/world/core/territory.hpp"
#include "scene/world/render/faction_color.hpp"
#include "scene/world/render/visible_tiles.hpp"

namespace scene::world {

namespace {

constexpr std::uint8_t BorderAlpha = 210;
constexpr float BorderWidth = 2.0f;

ui::Point to_point(::world::ScreenPoint point) { return {point.x, point.y}; }

ui::Color with_alpha(ui::Color color, std::uint8_t alpha) {
    color.a = alpha;
    return color;
}

} // namespace

void TerritoryRenderer::draw(ui::Canvas& canvas, ui::Size screen) const {
    const ::world::IsoProjection projection = camera_.projection(screen.width, screen.height);
    const TileRange range = visible_tiles(projection, screen);

    for (int y = range.first_y; y <= range.last_y; ++y) {
        for (int x = range.first_x; x <= range.last_x; ++x) {
            const ::world::TileCoord tile{x, y};
            const ::world::FactionId faction = ::world::claimant_at(registry_, tile);
            if (faction == ::world::NoFaction) {
                continue;
            }
            const ui::Color color = faction_color(faction, viewer_);
            const ::world::TileCorners diamond = projection.tile_corners(tile);
            const ui::Point top = to_point(diamond.top);
            const ui::Point right = to_point(diamond.right);
            const ui::Point bottom = to_point(diamond.bottom);
            const ui::Point left = to_point(diamond.left);

            // Each diamond edge faces one neighbour: top-right the tile at y - 1, right-bottom
            // x + 1, bottom-left y + 1, left-top x - 1.
            const ui::Color border = with_alpha(color, BorderAlpha);
            const auto edge = [&](::world::TileCoord neighbour, ui::Point from, ui::Point to) {
                if (::world::claimant_at(registry_, neighbour) != faction) {
                    canvas.fill_line(from, to, BorderWidth, border);
                }
            };
            edge({x, y - 1}, top, right);
            edge({x + 1, y}, right, bottom);
            edge({x, y + 1}, bottom, left);
            edge({x - 1, y}, left, top);
        }
    }
}

} // namespace scene::world
