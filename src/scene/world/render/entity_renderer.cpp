#include "scene/world/render/entity_renderer.hpp"

#include <string>

#include "graphics/sprite.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/selected.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/render/faction_color.hpp"
#include "ui/theme.hpp"

namespace scene::world {

namespace {
constexpr float LabelGap = 4.0f;
constexpr int LabelFontSize = 16;
constexpr float SelectionOutline = 2.0f;
// How far a label may stick out of its body's sides: an entity this close to the screen
// is kept so its label does not pop in and out at the edge.
constexpr float LabelOverhang = 128.0f;

// The health bar above the label of a damaged entity.
constexpr float HealthBarWidth = 40.0f;
constexpr float HealthBarHeight = 5.0f;
constexpr float HealthBarGap = 3.0f;
constexpr ui::Color HealthBarBackground{20, 22, 26, 220};
constexpr ui::Color HealthGood{70, 190, 80, 255};
constexpr ui::Color HealthLow{230, 200, 50, 255};
constexpr ui::Color HealthCritical{210, 60, 50, 255};
constexpr float HealthGoodAbove = 0.5f;
constexpr float HealthLowAbove = 0.25f;

ui::Color health_colour(float share) {
    if (share > HealthGoodAbove) {
        return HealthGood;
    }
    return share > HealthLowAbove ? HealthLow : HealthCritical;
}

// Draws the bar centred on `x` with its bottom edge at `bottom`.
void draw_health_bar(ui::Canvas& canvas, float x, float bottom, const ::world::Health& health) {
    const float share = static_cast<float>(health.current) / static_cast<float>(health.max);
    const float left = x - HealthBarWidth / 2.0f;
    const float top = bottom - HealthBarHeight;
    canvas.fill_rect({left, top, HealthBarWidth, HealthBarHeight}, HealthBarBackground);
    canvas.fill_rect({left, top, HealthBarWidth * share, HealthBarHeight}, health_colour(share));
}

bool reaches_screen(ui::Rect body, ui::Size screen) {
    const float top = body.y - LabelGap - static_cast<float>(LabelFontSize);
    return body.x + body.width + LabelOverhang >= 0.0f && body.x - LabelOverhang <= screen.width &&
           body.y + body.height >= 0.0f && top <= screen.height;
}

// What the entity covers on the ground, for the painter's algorithm: its footprint, or its
// point, so a character beside a big building is drawn on the right side of it.
::world::DepthBox depth_of(::world::WorldPoint point, const EntityLook& look) {
    const float half_x = look.footprint ? look.footprint->width / 2.0f : 0.0f;
    const float half_y = look.footprint ? look.footprint->height / 2.0f : 0.0f;
    return {{point.x - half_x, point.y - half_y}, {point.x + half_x, point.y + half_y}};
}
} // namespace

void EntityRenderer::draw(ui::Canvas& canvas, ui::Size screen) const {
    const ::world::IsoProjection projection = camera_.projection(screen.width, screen.height);
    // Sprites and cubes scale with the zoom, like the tiles.
    const LookContext context{sprites_, clock_ ? clock_() : 0.0f, projection.scale()};

    markers_.clear();
    boxes_.clear();
    for (const core::Entity& entity : registry_.entities()) {
        const auto* position = registry_.get<::world::Position>(entity.id);
        if (position == nullptr) {
            continue;
        }
        const EntityStyle& style = styles_.style_for(registry_, entity.id);
        if (!style.visible(registry_, entity.id)) {
            continue;
        }
        if (fog_ != nullptr && !fog_->sees(registry_, viewer_, entity.id)) {
            continue;
        }
        const ::world::ScreenPoint center = projection.world_to_screen(position->point);
        EntityLook look = style.look(registry_, entity.id, context);
        const ui::Rect body = look.sprite ? look.sprite->dest({center.x, center.y}, context.scale)
                                          : look.cube.bounds(center);
        if (!reaches_screen(body, screen)) {
            continue;
        }
        boxes_.push_back(depth_of(position->point, look));
        markers_.push_back({&entity, &style, center, std::move(look), body});
    }

    for (const std::size_t index : ::world::painter_order(boxes_)) {
        const Marker& marker = markers_[index];
        // The sprite, anchored on the ground point; the cube when there is none or its
        // texture does not load.
        ui::Rect body = marker.body;
        if (!marker.look.sprite || !graphics::draw_frame(canvas, *marker.look.sprite, body)) {
            marker.look.cube.draw(canvas, marker.center);
            body = marker.look.cube.bounds(marker.center);
        }
        // Selected units are outlined (box selection, see UnitCommand).
        if (registry_.has<::world::Selected>(marker.entity->id)) {
            canvas.stroke_rect(body, ui::theme::Accent, SelectionOutline);
        }
        const std::string label = marker.style->label(registry_, *marker.entity);
        const ui::Size text = canvas.measure_text(label, LabelFontSize);
        const float label_top = body.y - LabelGap - text.height;
        canvas.draw_text(label, {marker.center.x - text.width / 2.0f, label_top}, LabelFontSize,
                         faction_color(::world::owner_of(registry_, marker.entity->id), viewer_));
        // Only a damaged entity shows its health.
        const auto* health = registry_.get<::world::Health>(marker.entity->id);
        if (health != nullptr && health->max > 0 && health->current < health->max) {
            draw_health_bar(canvas, marker.center.x, label_top - HealthBarGap, *health);
        }
    }
}

} // namespace scene::world
