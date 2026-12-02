#pragma once

#include "scene/world/core/isometric.hpp"

namespace world {

// Compass angles in degrees, as seen on screen: 0 is North (screen up), growing clockwise.
inline constexpr float NorthDegrees = 0.0f;
inline constexpr float EastDegrees = 90.0f;
inline constexpr float SouthDegrees = 180.0f;
inline constexpr float WestDegrees = 270.0f;

// Where a character or vehicle looks: an angle in degrees in [0, 360), 0 = North (screen
// up), clockwise. Every character has one (spawn_character()); the CharacterMoveSystem
// turns it towards where it walks (it stays when it stops) and the VehicleDriveSystem to
// a vehicle's heading. The view snaps it to a compass point (graphics::compass_direction).
// Not saved.
struct Facing {
    float degrees = SouthDegrees;
};

// The facing angle (degrees in [0, 360), see Facing) of a movement along world
// `direction` (not normalized), exact, not snapped. A zero direction gives South.
float facing_of(WorldPoint direction);

// The unit world direction a facing angle (degrees, see Facing) looks along: the inverse of
// facing_of().
WorldPoint direction_of(float degrees);

} // namespace world
