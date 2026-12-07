#include "scene/world/render/fog_renderer.hpp"

#include <algorithm>
#include <string>
#include <unordered_set>

#include "scene/world/core/construction/construction.hpp"
#include "scene/world/render/faction_color.hpp"
#include "scene/world/render/visible_tiles.hpp"

namespace scene::world {

namespace {

constexpr ui::Color Unknown{0, 0, 0, 255};
constexpr ui::Color ExploredShade{0, 0, 0, 140};
// Alpha of a remembered building's footprint (a sites' is fainter).
constexpr unsigned char RememberedAlpha = 150;
constexpr unsigned char RememberedSiteAlpha = 80;
constexpr int LabelFontSize = 14;

ui::Point to_point(::world::ScreenPoint point) { return {point.x, point.y}; }

// Fills the world rectangle [from, to) as an isometric diamond.
void fill_area(ui::Canvas& canvas, const ::world::IsoProjection& projection,
               ::world::WorldPoint from, ::world::WorldPoint to, ui::Color color) {
    const ui::Point top = to_point(projection.world_to_screen(from));
    const ui::Point right = to_point(projection.world_to_screen({to.x, from.y}));
    const ui::Point bottom = to_point(projection.world_to_screen(to));
    const ui::Point left = to_point(projection.world_to_screen({from.x, to.y}));
    canvas.fill_triangle(top, left, bottom, color);
    canvas.fill_triangle(top, bottom, right, color);
}

} // namespace

void FogRenderer::draw(ui::Canvas& canvas, ui::Size screen) const {
    const ::world::IsoProjection projection = camera_.projection(screen.width, screen.height);
    const TileRange tiles = visible_tiles(projection, screen);
    const ::world::ChunkCoord first = ::world::chunk_of({tiles.first_x, tiles.first_y});
    const ::world::ChunkCoord last = ::world::chunk_of({tiles.last_x, tiles.last_y});
    constexpr float Size = static_cast<float>(::world::ChunkSize);

    // A building over several explored chunks is remembered in each: drawn once.
    std::unordered_set<core::EntityId> drawn;
    for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
            const ::world::ChunkVisibility visibility = fog_.visibility(viewer_, {x, y});
            if (visibility == ::world::ChunkVisibility::Visible) {
                continue;
            }
            const ::world::WorldPoint from{x * Size, y * Size};
            const ::world::WorldPoint to{from.x + Size, from.y + Size};
            if (visibility == ::world::ChunkVisibility::Unknown) {
                fill_area(canvas, projection, from, to, Unknown);
                continue;
            }
            fill_area(canvas, projection, from, to, ExploredShade);
            for (const ::world::SeenBuilding& seen : fog_.remembered(viewer_, {x, y})) {
                if (!drawn.insert(seen.id).second) {
                    continue;
                }
                const ::world::WorldPoint origin{static_cast<float>(seen.tile.x),
                                                 static_cast<float>(seen.tile.y)};
                const ::world::WorldPoint end{origin.x + seen.size.width,
                                              origin.y + seen.size.height};
                ui::Color color = faction_color(seen.owner, viewer_);
                color.a = seen.site ? RememberedSiteAlpha : RememberedAlpha;
                fill_area(canvas, projection, origin, end, color);

                const auto* construction = ::world::find_construction(seen.type);
                if (construction == nullptr) {
                    continue;
                }
                const std::string& label = construction->name;
                const ui::Size text = canvas.measure_text(label, LabelFontSize);
                const ::world::ScreenPoint centre = projection.world_to_screen(
                    {(origin.x + end.x) / 2.0f, (origin.y + end.y) / 2.0f});
                canvas.draw_text(label, {centre.x - text.width / 2.0f, centre.y - text.height / 2.0f},
                                 LabelFontSize, faction_color(seen.owner, viewer_));
            }
        }
    }
}

} // namespace scene::world
