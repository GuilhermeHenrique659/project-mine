#include "scene/world/core/vehicle_drive.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace world {

namespace {

// Off by more than this (radians) and the driver turns at full lock.
constexpr float FullSteerAngle = std::numbers::pi_v<float> / 4.0f;
// Closer than this (radians) counts as straight ahead.
constexpr float AlignedAngle = 0.02f;

// Moves a track's speed towards `target`: it gains speed at `acceleration` while pushing
// further the way it goes, and loses it at `braking` otherwise (slowing or reversing).
float approach(float current, float target, const TrackedDriveSpec& spec, float delta_time) {
    if (current == target) {
        return current;
    }
    const bool speeding_up = std::abs(target) > std::abs(current) && current * target >= 0.0f;
    const float rate = speeding_up ? spec.acceleration : spec.braking;
    const float change = rate * delta_time;
    if (std::abs(target - current) <= change) {
        return target;
    }
    return current + (target > current ? change : -change);
}

} // namespace

void step_drive(TrackedDrive& drive, DriveControl control, float delta_time) {
    const float left = std::clamp(control.throttle + control.steer, -1.0f, 1.0f);
    const float right = std::clamp(control.throttle - control.steer, -1.0f, 1.0f);
    drive.left = approach(drive.left, left * drive.spec.max_speed, drive.spec, delta_time);
    drive.right = approach(drive.right, right * drive.spec.max_speed, drive.spec, delta_time);
    drive.heading += (drive.left - drive.right) / drive.spec.track_gauge * delta_time;
    drive.heading = std::remainder(drive.heading, 2.0f * std::numbers::pi_v<float>);
}

WorldPoint heading_vector(const TrackedDrive& drive) {
    return {std::cos(drive.heading), std::sin(drive.heading)};
}

WorldPoint velocity_of(const TrackedDrive& drive) {
    const float speed = (drive.left + drive.right) / 2.0f;
    const WorldPoint heading = heading_vector(drive);
    return {heading.x * speed, heading.y * speed};
}

DriveControl control_towards(const TrackedDrive& drive, WorldPoint direction) {
    if (direction.x == 0.0f && direction.y == 0.0f) {
        return {};
    }
    const WorldPoint heading = heading_vector(drive);
    // Signed angle from the heading to the direction; positive is clockwise on screen.
    const float off = std::atan2(heading.x * direction.y - heading.y * direction.x,
                                 heading.x * direction.x + heading.y * direction.y);
    const float steer = std::abs(off) < AlignedAngle ? 0.0f : std::clamp(off / FullSteerAngle, -1.0f, 1.0f);
    const float throttle = std::max(0.0f, std::cos(off));
    return {std::abs(off) < AlignedAngle ? 1.0f : throttle, steer};
}

} // namespace world
