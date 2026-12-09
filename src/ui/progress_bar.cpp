#include "ui/progress_bar.hpp"

#include <algorithm>

namespace ui {

Size ProgressBar::preferred_size(const Canvas&) const { return resolve_size({0.0f, 0.0f}); }

void ProgressBar::draw(Canvas& canvas) const {
    draw_box(canvas, style_.background, style_.border_color);
    if (progress_ <= 0.0f) {
        return;
    }
    canvas.fill_rect({bounds_.x, bounds_.y, bounds_.width * progress_, bounds_.height}, style_.foreground);
}

void ProgressBar::set_progress(float progress) { progress_ = std::clamp(progress, 0.0f, 1.0f); }

} // namespace ui
