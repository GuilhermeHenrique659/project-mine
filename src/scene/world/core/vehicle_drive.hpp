#pragma once

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Advances a tracked drive by `delta_time` under `control`: each track speeds towards its
// target (left = throttle + steer, right = throttle - steer, clamped to [-1, 1], times
// max_speed) at the spec's acceleration, or slows at its braking when the target is
// slower or the other way; then the heading turns by (left - right) / track_gauge.
void step_drive(TrackedDrive& drive, DriveControl control, float delta_time);

// World velocity (tiles/s) of the drive: the mean of both tracks along the heading.
WorldPoint velocity_of(const TrackedDrive& drive);

// Unit vector of the world direction the drive points to.
WorldPoint heading_vector(const TrackedDrive& drive);

// The control a driver gives to head along world `direction` (not normalized): steer
// towards it, and throttle ahead only once it is roughly in front (none when it is more
// than a right angle away). A zero direction gives no control.
DriveControl control_towards(const TrackedDrive& drive, WorldPoint direction);

} // namespace world
