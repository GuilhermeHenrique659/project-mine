#include <gtest/gtest.h>

#include "support/fake_canvas.hpp"
#include "ui/progress_bar.hpp"

namespace {

constexpr ui::Color Fill{10, 200, 10, 255};

// The width of the fill drawn in the bar's foreground colour (0 when none).
float filled_width(const FakeCanvas& canvas) {
    for (const FilledRect& fill : canvas.fills) {
        if (fill.color == Fill) {
            return fill.rect.width;
        }
    }
    return 0.0f;
}

} // namespace

TEST(ProgressBar, FillsItsProgressShareOfTheWidthFromTheLeft) {
    // Given
    FakeCanvas canvas;
    ui::ProgressBar bar(ui::Style{}.with_foreground(Fill).with_height(10.0f));
    bar.layout({20.0f, 5.0f, 200.0f, 10.0f}, canvas);

    // When
    bar.set_progress(0.25f);
    bar.draw(canvas);

    // Then
    EXPECT_FLOAT_EQ(filled_width(canvas), 50.0f);
}

TEST(ProgressBar, ClampsProgressOutsideZeroToOne) {
    // Given
    FakeCanvas canvas;
    ui::ProgressBar bar(ui::Style{}.with_foreground(Fill).with_height(10.0f));
    bar.layout({0.0f, 0.0f, 200.0f, 10.0f}, canvas);

    // When
    bar.set_progress(1.5f);
    bar.draw(canvas);
    const float over = filled_width(canvas);
    bar.set_progress(-1.0f);

    // Then
    EXPECT_FLOAT_EQ(over, 200.0f);
    EXPECT_FLOAT_EQ(bar.progress(), 0.0f);
}
