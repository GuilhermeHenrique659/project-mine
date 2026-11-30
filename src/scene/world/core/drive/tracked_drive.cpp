#include "scene/world/core/drive/tracked_drive.hpp"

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

void TrackedDrive::step(DriveControl control, float delta_time) {
    const float left = std::clamp(control.throttle + control.steer, -1.0f, 1.0f);
    const float right = std::clamp(control.throttle - control.steer, -1.0f, 1.0f);
    state_.left = approach(state_.left, left * spec_.max_speed, spec_, delta_time);
    state_.right = approach(state_.right, right * spec_.max_speed, spec_, delta_time);
    // The turn eases towards what the tracks ask for instead of jumping to it.
    const float wanted_turn = (state_.left - state_.right) / spec_.track_gauge;
    state_.turn_rate +=
        (wanted_turn - state_.turn_rate) * (1.0f - std::exp(-spec_.turn_response * delta_time));
    state_.heading += state_.turn_rate * delta_time;
    state_.heading = std::remainder(state_.heading, 2.0f * std::numbers::pi_v<float>);
    // The velocity heads for the tracks' speed along the heading, but their traction
    // changes it only so fast: after a swing at speed it keeps going its old way and
    // bends round (a drift).
    const WorldPoint ahead = forward();
    const float speed = (state_.left + state_.right) / 2.0f;
    const WorldPoint target{ahead.x * speed, ahead.y * speed};
    const WorldPoint gap{target.x - state_.velocity.x, target.y - state_.velocity.y};
    const float distance = std::hypot(gap.x, gap.y);
    const float change = spec_.grip * delta_time;
    if (distance <= change) {
        state_.velocity = target;
        return;
    }
    state_.velocity.x += gap.x / distance * change;
    state_.velocity.y += gap.y / distance * change;
}

WorldPoint TrackedDrive::forward() const {
    return {std::cos(state_.heading), std::sin(state_.heading)};
}

DriveControl TrackedDrive::control_towards(WorldPoint direction) const {
    if (direction.x == 0.0f && direction.y == 0.0f) {
        return {};
    }
    const WorldPoint heading = forward();
    // Signed angle from the heading to the direction; positive is clockwise on screen.
    const float off = std::atan2(heading.x * direction.y - heading.y * direction.x,
                                 heading.x * direction.x + heading.y * direction.y);
    if (std::abs(off) < AlignedAngle) {
        return {1.0f, 0.0f};
    }
    return {std::max(0.0f, std::cos(off)), std::clamp(off / FullSteerAngle, -1.0f, 1.0f)};
}

void TrackedDrive::on_blocked() {
    const float mean = (state_.left + state_.right) / 2.0f;
    state_.left -= mean;
    state_.right -= mean;
    state_.velocity = {};
}

} // namespace world
