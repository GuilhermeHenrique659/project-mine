#pragma once

#include <cmath>
#include <numbers>

#include "scene/world/core/isometric.hpp"

// Small physics helpers the VehicleDrive implementations share.
namespace world::drive_math {

// Moves a speed towards `target`: it gains speed at `acceleration` while pushing further
// the way it goes, and loses it at `braking` otherwise (slowing or reversing).
inline float approach_speed(float current, float target, float acceleration, float braking,
                            float delta_time) {
    if (current == target) {
        return current;
    }
    const bool speeding_up = std::abs(target) > std::abs(current) && current * target >= 0.0f;
    const float change = (speeding_up ? acceleration : braking) * delta_time;
    if (std::abs(target - current) <= change) {
        return target;
    }
    return current + (target > current ? change : -change);
}

// Moves a velocity towards `target` by at most `max_change` (traction: after a swing at
// speed the body keeps going its old way and bends round).
inline WorldPoint pull_velocity(WorldPoint velocity, WorldPoint target, float max_change) {
    const WorldPoint gap{target.x - velocity.x, target.y - velocity.y};
    const float gap_length = length(gap);
    if (gap_length <= max_change) {
        return target;
    }
    return {velocity.x + gap.x / gap_length * max_change,
            velocity.y + gap.y / gap_length * max_change};
}

// The unit world vector of a heading (radians).
inline WorldPoint heading_vector(float heading) { return {std::cos(heading), std::sin(heading)}; }

// A heading wrapped into [-pi, pi].
inline float wrap_angle(float angle) {
    return std::remainder(angle, 2.0f * std::numbers::pi_v<float>);
}

// Signed angle (radians) from `from` to `to`; positive is clockwise on screen.
inline float signed_angle(WorldPoint from, WorldPoint to) {
    return std::atan2(from.x * to.y - from.y * to.x, from.x * to.x + from.y * to.y);
}

} // namespace world::drive_math
