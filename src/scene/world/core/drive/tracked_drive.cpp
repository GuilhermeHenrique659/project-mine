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
    // Slow enough to stop within the distance left (its length), braking no harder than
    // the tracks grip, and slower still the further the target is off to the side, so
    // the turn is tight enough to reach it instead of circling it.
    // Planned at half its deceleration: the body lags behind the tracks.
    const float left = std::hypot(direction.x, direction.y);
    const float stopping = std::sqrt(std::min(spec_.braking, spec_.grip) * left);
    const float limit = std::min(1.0f, stopping / spec_.max_speed);
    // More than FullSteerAngle off, it turns on the spot before driving on.
    const float facing = std::max(0.0f, 1.0f - std::abs(off) / FullSteerAngle);
    const float throttle = std::min(limit, facing);
    // Steer on where the hull will point once its current turn is stopped, not where it
    // points now, so a heavy turn is eased off in time instead of overshooting.
    const float ahead_of_turn = off - state_.turn_rate * turn_stop_time();
    if (std::abs(ahead_of_turn) < AlignedAngle) {
        return {std::abs(off) < AlignedAngle ? limit : throttle, 0.0f};
    }
    return {throttle, std::clamp(ahead_of_turn / FullSteerAngle, -1.0f, 1.0f)};
}

float TrackedDrive::turn_stop_time() const {
    // The tracks brake out of a full-speed pivot, and the turn follows them.
    return spec_.max_speed / spec_.braking + 1.0f / spec_.turn_response;
}

void TrackedDrive::on_blocked() {
    const float mean = (state_.left + state_.right) / 2.0f;
    state_.left -= mean;
    state_.right -= mean;
    state_.velocity = {};
}

} // namespace world
