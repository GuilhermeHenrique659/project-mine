#include "scene/world/render/shot_renderer.hpp"

#include <cmath>
#include <cstdint>

namespace scene::world {

namespace {
constexpr ui::Color TraceColor{255, 220, 90, 255};
// Width of the line on screen at the default zoom, in pixels.
constexpr float TraceWidth = 2.0f;
} // namespace

ShotRenderer::ShotRenderer(const WorldModel& model) : model_(model) {}

void ShotRenderer::draw(ui::Canvas& canvas, ui::Size screen) const {
    const ::world::IsoProjection projection = model_.camera().projection(screen.width, screen.height);
    for (const ShotTrace& trace : model_.shot_traces()) {
        const ::world::ScreenPoint a = projection.world_to_screen(trace.from);
        const ::world::ScreenPoint b = projection.world_to_screen(trace.to);
        const float fade = 1.0f - trace.age / ShotTraceDuration;
        ui::Color color = TraceColor;
        color.a = static_cast<std::uint8_t>(255.0f * std::fmax(0.0f, fade));
        canvas.fill_line({a.x, a.y}, {b.x, b.y}, TraceWidth, color);
    }
}

} // namespace scene::world
