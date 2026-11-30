#include "graphics/compass.hpp"

#include <cmath>

namespace graphics {

Direction compass_direction(float degrees) {
    constexpr float PointDegrees = 360.0f / DirectionCount;
    const int index = static_cast<int>(std::lround(degrees / PointDegrees));
    return static_cast<Direction>((index % DirectionCount + DirectionCount) % DirectionCount);
}

} // namespace graphics
