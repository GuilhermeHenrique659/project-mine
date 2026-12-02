#include "scene/world/core/components/facing.hpp"

#include <cmath>
#include <numbers>

namespace world {

float facing_of(WorldPoint direction) {
    if (direction.x == 0.0f && direction.y == 0.0f) {
        return SouthDegrees;
    }
    // On screen (2:1 tiles) world x goes (+2, +1) and world y (-2, +1), y pointing down.
    const float screen_x = 2.0f * (direction.x - direction.y);
    const float screen_y = direction.x + direction.y;
    // Clockwise from screen up.
    const float degrees = std::atan2(screen_x, -screen_y) * 180.0f / std::numbers::pi_v<float>;
    const float turned = degrees < 0.0f ? degrees + 360.0f : degrees;
    // A hair left of North can round up to a full turn.
    return turned >= 360.0f ? NorthDegrees : turned;
}

WorldPoint direction_of(float degrees) {
    const float radians = degrees * std::numbers::pi_v<float> / 180.0f;
    // Back from the screen direction (see facing_of): screen x = 2 (x - y), screen y = x + y.
    const float half_screen_x = std::sin(radians) / 2.0f;
    const float screen_y = -std::cos(radians);
    const WorldPoint direction{(half_screen_x + screen_y) / 2.0f, (screen_y - half_screen_x) / 2.0f};
    const float magnitude = length(direction);
    return {direction.x / magnitude, direction.y / magnitude};
}

} // namespace world
