#include "scene/world/render/player_aim.hpp"

#include <cmath>
#include <numbers>
#include <utility>

#include "scene/world/core/components/position.hpp"

namespace scene::world {

namespace {
constexpr ui::Color AimColor{255, 235, 150, 90};
constexpr ui::Color TargetColor{230, 60, 50, 230};
// The blast area: red where a shell would go, grey where it would not (out of range, too
// close, nothing to fire at).
constexpr ui::Color BlastFill{230, 60, 50, 45};
constexpr ui::Color BlastEdge{230, 60, 50, 200};
constexpr ui::Color IdleBlastFill{200, 200, 200, 30};
constexpr ui::Color IdleBlastEdge{200, 200, 200, 160};
// Widths on screen at the default zoom, in pixels.
constexpr float AimWidth = 1.5f;
constexpr float BlastEdgeWidth = 2.0f;
constexpr float TargetSize = 7.0f;
// Sides of the polygon the blast circle is drawn as.
constexpr int BlastSegments = 32;

// A small diamond centred on `at`, `size` pixels from the centre to each corner.
void fill_diamond(ui::Canvas& canvas, ::world::ScreenPoint at, float size, ui::Color color) {
    const ui::Point top{at.x, at.y - size};
    const ui::Point right{at.x + size, at.y};
    const ui::Point bottom{at.x, at.y + size};
    const ui::Point left{at.x - size, at.y};
    canvas.fill_triangle(top, right, bottom, color);
    canvas.fill_triangle(top, bottom, left, color);
}
// The circle of `radius` tiles around world `centre`, drawn on the ground (an ellipse on the
// isometric screen): a translucent fill and its edge.
void fill_ground_circle(ui::Canvas& canvas, const ::world::IsoProjection& projection,
                        ::world::WorldPoint centre, float radius, ui::Color fill, ui::Color edge,
                        float edge_width) {
    const ::world::ScreenPoint middle = projection.world_to_screen(centre);
    ::world::ScreenPoint previous{};
    for (int i = 0; i <= BlastSegments; ++i) {
        const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / BlastSegments;
        const ::world::ScreenPoint point = projection.world_to_screen(
            {centre.x + radius * std::cos(angle), centre.y + radius * std::sin(angle)});
        if (i > 0) {
            canvas.fill_triangle({middle.x, middle.y}, {previous.x, previous.y}, {point.x, point.y},
                                 fill);
            canvas.fill_line({previous.x, previous.y}, {point.x, point.y}, edge_width, edge);
        }
        previous = point;
    }
}

} // namespace

PlayerAim::PlayerAim(WorldModel& model, std::shared_ptr<const input::Pointer> pointer)
    : model_(model), pointer_(std::move(pointer)) {}

bool PlayerAim::visible() const {
    return !model_.is_paused() && !model_.is_player_menu_open() && model_.transfer_target() == 0;
}

bool PlayerAim::captures_pointer(ui::Point) const {
    return pointer_->secondary_down() || (fired_ && pointer_->secondary_released());
}

void PlayerAim::update() {
    // Until the first draw records the screen size, the pointer cannot be placed in the world.
    if (screen_.width <= 0.0f || screen_.height <= 0.0f) {
        return;
    }
    const bool trigger = pointer_->down();
    const bool pressed = trigger && !trigger_held_;
    trigger_held_ = trigger;
    if (!pointer_->secondary_down()) {
        model_.stop_aiming();
        fired_ = false;
        return;
    }
    const input::PointerPosition at = pointer_->position();
    model_.aim(model_.camera().projection(screen_.width, screen_.height).screen_to_world({at.x, at.y}));
    if (!pressed) {
        return;
    }
    model_.fire_aimed();
    fired_ = true;
}

void PlayerAim::draw(ui::Canvas& canvas, ui::Size screen) const {
    screen_ = screen;
    const auto* player = model_.registry().get<::world::Position>(model_.player_id());
    if (!model_.is_aiming() || player == nullptr) {
        return;
    }
    const ::world::IsoProjection projection = model_.camera().projection(screen.width, screen.height);
    const float scale = projection.scale();
    const ::world::ScreenPoint from = projection.world_to_screen(player->point);
    if (const auto blast = model_.blast_preview()) {
        fill_ground_circle(canvas, projection, blast->centre, blast->radius,
                           blast->fires ? BlastFill : IdleBlastFill,
                           blast->fires ? BlastEdge : IdleBlastEdge, BlastEdgeWidth * scale);
        for (const core::EntityId caught : blast->caught) {
            if (const auto* at = model_.registry().get<::world::Position>(caught)) {
                fill_diamond(canvas, projection.world_to_screen(at->point), TargetSize * scale,
                             TargetColor);
            }
        }
    }
    for (const ::world::Pellet& pellet : model_.aim_preview()) {
        const ::world::ScreenPoint end = projection.world_to_screen(pellet.end);
        canvas.fill_line({from.x, from.y}, {end.x, end.y}, AimWidth * scale, AimColor);
        const auto* target = model_.registry().get<::world::Position>(pellet.target);
        if (target != nullptr) {
            fill_diamond(canvas, projection.world_to_screen(target->point), TargetSize * scale,
                         TargetColor);
        }
    }
}

} // namespace scene::world
