#include "ui/canvas.hpp"

#include <algorithm>
#include <cmath>

namespace ui {

void Canvas::fill_line(Point a, Point b, float width, Color color) {
    const float length = std::hypot(b.x - a.x, b.y - a.y);
    if (length <= 0.0f) {
        return;
    }
    // Half the width, perpendicular to the line.
    const float nx = -(b.y - a.y) / length * width * 0.5f;
    const float ny = (b.x - a.x) / length * width * 0.5f;
    const Point p1{a.x + nx, a.y + ny};
    const Point p2{a.x - nx, a.y - ny};
    const Point p3{b.x - nx, b.y - ny};
    const Point p4{b.x + nx, b.y + ny};
    fill_triangle(p1, p2, p3, color);
    fill_triangle(p1, p3, p4, color);
}

void Canvas::push_clip(Rect rect) {
    if (!clips_.empty()) {
        const Rect& outer = clips_.back();
        const float left = std::max(rect.x, outer.x);
        const float top = std::max(rect.y, outer.y);
        const float right = std::min(rect.x + rect.width, outer.x + outer.width);
        const float bottom = std::min(rect.y + rect.height, outer.y + outer.height);
        rect = {left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top)};
    }
    clips_.push_back(rect);
    apply_clip(clips_.back());
}

void Canvas::pop_clip() {
    if (clips_.empty()) {
        return;
    }
    clips_.pop_back();
    apply_clip(clips_.empty() ? std::nullopt : std::optional<Rect>{clips_.back()});
}

} // namespace ui
