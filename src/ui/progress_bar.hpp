#pragma once

#include <memory>

#include "ui/style.hpp"
#include "ui/theme.hpp"
#include "ui/widget.hpp"

namespace ui {

// A horizontal bar filled from the left by `progress` (0 to 1, clamped) of its width: the
// style's background behind, its foreground for the filled part, its border around. Its
// size comes from the style (width, height); without a width it takes what its box gives.
class ProgressBar : public Widget {
public:
    explicit ProgressBar(Style style) : Widget(std::move(style)) {}

    Size preferred_size(const Canvas& canvas) const override;
    void draw(Canvas& canvas) const override;

    void set_progress(float progress);
    float progress() const { return progress_; }

private:
    float progress_ = 0.0f;
};

class ProgressBarBuilder {
public:
    ProgressBarBuilder& style(Style style) { style_ = std::move(style); return *this; }
    std::unique_ptr<ProgressBar> build() { return std::make_unique<ProgressBar>(style_); }

private:
    Style style_ = theme::progress_bar_style();
};

inline ProgressBarBuilder progress_bar() { return ProgressBarBuilder{}; }

} // namespace ui
