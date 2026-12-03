#pragma once

#include <algorithm>
#include <cmath>

#include "scene/world/core/isometric.hpp"
#include "ui/geometry.hpp"

namespace scene::world {

// An inclusive range of tiles.
struct TileRange {
    int first_x = 0;
    int last_x = 0;
    int first_y = 0;
    int last_y = 0;
};

// The tiles that can be on a screen of `screen` size: the world-space bounds of its four
// corners, plus one tile of margin because a diamond sticks out of its tile's centre.
inline TileRange visible_tiles(const ::world::IsoProjection& projection, ui::Size screen) {
    const ::world::WorldPoint corners[] = {
        projection.screen_to_world({0.0f, 0.0f}), projection.screen_to_world({screen.width, 0.0f}),
        projection.screen_to_world({0.0f, screen.height}),
        projection.screen_to_world({screen.width, screen.height})};
    float min_x = corners[0].x, max_x = corners[0].x, min_y = corners[0].y, max_y = corners[0].y;
    for (const ::world::WorldPoint& corner : corners) {
        min_x = std::min(min_x, corner.x);
        max_x = std::max(max_x, corner.x);
        min_y = std::min(min_y, corner.y);
        max_y = std::max(max_y, corner.y);
    }
    return {static_cast<int>(std::floor(min_x)) - 1, static_cast<int>(std::floor(max_x)) + 1,
            static_cast<int>(std::floor(min_y)) - 1, static_cast<int>(std::floor(max_y)) + 1};
}

} // namespace scene::world
