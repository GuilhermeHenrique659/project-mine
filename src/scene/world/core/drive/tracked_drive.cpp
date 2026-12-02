#include "scene/world/core/drive/tracked_drive.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "scene/world/core/drive/drive_math.hpp"

namespace world {

namespace {

using namespace drive_math;

// Off by more than this (radians) and the driver turns at full lock.
constexpr float FullSteerAngle = std::numbers::pi_v<float> / 4.0f;
// Closer than this (radians) counts as straight ahead.
constexpr float AlignedAngle = 0.02f;

} // namespace

void TrackedDrive::step(DriveControl control, float delta_time) {
    const float left = std::clamp(control.throttle + control.steer, -1.0f, 1.0f);
    const float right = std::clamp(control.throttle - control.steer, -1.0f, 1.0f);
    // The hull's momentum (the tracks' common speed) changes slowly, the pivot (their
    // difference) stops soon after the steering is let go.
    const float common = approach_speed((state_.left + state_.right) / 2.0f,
                                        (left + right) / 2.0f * spec_.max_speed,
                                        spec_.acceleration, spec_.braking, delta_time);
    const float pivot = approach_speed((state_.left - state_.right) / 2.0f,
                                       (left - right) / 2.0f * spec_.max_speed,
                                       spec_.acceleration, spec_.pivot_braking, delta_time);
    state_.left = common + pivot;
    state_.right = common - pivot;
    // The turn eases towards what the tracks ask for instead of jumping to it.
    const float wanted_turn = (state_.left - state_.right) / spec_.track_gauge;
    state_.turn_rate +=
        (wanted_turn - state_.turn_rate) * (1.0f - std::exp(-spec_.turn_response * delta_time));
    state_.heading = wrap_angle(state_.heading + state_.turn_rate * delta_time);
}

WorldPoint TrackedDrive::velocity() const {
    const WorldPoint ahead = forward();
    const float speed = (state_.left + state_.right) / 2.0f;
    return {ahead.x * speed, ahead.y * speed};
}

WorldPoint TrackedDrive::forward() const {
    return heading_vector(state_.heading);
}

DriveControl TrackedDrive::control_towards(WorldPoint direction) const {
    if (direction.x == 0.0f && direction.y == 0.0f) {
        return {};
    }
    const float off = signed_angle(forward(), direction);
    // Slow enough to stop within the distance left (its length), and slower still the
    // further the target is off to the side, so the turn is tight enough to reach it
    // instead of circling it.
    const float left = length(direction);
    const float stopping = std::sqrt(spec_.braking * left);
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
    // The tracks stop a full-speed pivot, and the turn follows them.
    return spec_.max_speed / spec_.pivot_braking + 1.0f / spec_.turn_response;
}

void TrackedDrive::on_blocked() {
    const float mean = (state_.left + state_.right) / 2.0f;
    state_.left -= mean;
    state_.right -= mean;
}

} // namespace world
