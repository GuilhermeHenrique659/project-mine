#pragma once

namespace graphics {

// The eight compass points a sprite can face, as seen on screen: North is screen up, East
// screen right. In order, clockwise from North (sprite sheet rows use it).
enum class Direction { North, NorthEast, East, SouthEast, South, SouthWest, West, NorthWest };

inline constexpr int DirectionCount = 8;

// The compass point closest to a facing angle (degrees, 0 = North, clockwise; any value,
// wrapped to one turn).
Direction compass_direction(float degrees);

} // namespace graphics
