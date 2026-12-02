#include "scene/world/core/drive/wheeled_drive.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "scene/world/core/drive/drive_math.hpp"

namespace world {

namespace {

using namespace drive_math;

constexpr float Degree = std::numbers::pi_v<float> / 180.0f;
// Further off than this (radians), the target is behind: it backs up to turn round.
constexpr float StartReversingAngle = 110.0f * Degree;
// Backing up, it keeps reversing until the target is within this (radians) of its nose.
constexpr float StopReversingAngle = 60.0f * Degree;
// Backing up, it keeps reversing until the point is this many turn radii from the centre
// of its tightest turn, so it does not dither on the edge of that circle.
constexpr float ClearOfTurn = 1.25f;
// Closer than this (radians) counts as straight ahead.
constexpr float AlignedAngle = 0.02f;

} // namespace

void WheeledDrive::step(DriveControl control, float delta_time) {
    const float throttle = std::clamp(control.throttle, -1.0f, 1.0f);
    const float target_speed = throttle * (throttle >= 0.0f ? spec_.max_speed : spec_.reverse_speed);
    state_.speed = approach_speed(state_.speed, target_speed, spec_.acceleration, spec_.braking,
                                  delta_time);
    // The wheels swing towards where the driver steers instead of snapping there.
    const float target_steer = std::clamp(control.steer, -1.0f, 1.0f) * spec_.max_steer_angle;
    const float swing = spec_.steer_rate * delta_time;
    state_.steer_angle += std::clamp(target_steer - state_.steer_angle, -swing, swing);
    // The bicycle model: rolling along an arc of radius wheelbase / tan(steer), so it does
    // not turn while standing and turns the other way in reverse.
    float turn_rate = state_.speed * std::tan(state_.steer_angle) / spec_.wheelbase;
    // The tyres hold only so much sideways acceleration (turn rate times speed): past it
    // the arc opens up instead of the vehicle sliding.
    if (state_.speed != 0.0f) {
        const float max_turn = spec_.grip / std::abs(state_.speed);
        turn_rate = std::clamp(turn_rate, -max_turn, max_turn);
    }
    state_.turn_rate = turn_rate;
    state_.heading = wrap_angle(state_.heading + turn_rate * delta_time);
}

WorldPoint WheeledDrive::velocity() const {
    // The rear axle rolls along the heading; the centre sits half a wheelbase ahead of it
    // and swings sideways as the body turns about the axle.
    const WorldPoint ahead = forward();
    const float swing = state_.turn_rate * spec_.wheelbase / 2.0f;
    return {ahead.x * state_.speed - ahead.y * swing, ahead.y * state_.speed + ahead.x * swing};
}

WorldPoint WheeledDrive::forward() const { return heading_vector(state_.heading); }

float WheeledDrive::turn_radius() const {
    return spec_.wheelbase / std::tan(spec_.max_steer_angle);
}

DriveControl WheeledDrive::control_towards(WorldPoint direction) const {
    if (direction.x == 0.0f && direction.y == 0.0f) {
        return {};
    }
    const float off = signed_angle(forward(), direction);
    const float left = length(direction);
    // Its tightest forward turn to that side is a circle touching it at its position; a
    // point inside that circle cannot be reached by rolling forward.
    // At speed the tyres' grip opens the tightest arc wider than full lock.
    const float radius = std::max(turn_radius(), state_.speed * state_.speed / spec_.grip);
    const WorldPoint side{-std::sin(state_.heading), std::cos(state_.heading)};
    const float side_sign = off >= 0.0f ? 1.0f : -1.0f;
    // It turns about its rear axle, half a wheelbase behind its position.
    const float back = spec_.wheelbase / 2.0f;
    const WorldPoint ahead = forward();
    const WorldPoint centre{side.x * radius * side_sign - ahead.x * back,
                            side.y * radius * side_sign - ahead.y * back};
    const bool reversing = state_.speed < 0.0f;
    // The body's centre circles that centre half a wheelbase off the axle, a bit wider.
    const float body_radius = std::hypot(radius, back);
    const bool inside_turn =
        distance(centre, direction) < body_radius * (reversing ? ClearOfTurn : 1.0f);
    const float reverse_beyond = reversing ? StopReversingAngle : StartReversingAngle;
    if (std::abs(off) > reverse_beyond || inside_turn) {
        // Backing up with the wheels turned the other way swings the nose towards it.
        const float stopping = std::sqrt(spec_.braking * left);
        return {-std::min(1.0f, stopping / spec_.reverse_speed), -side_sign};
    }
    // Slow enough to stop within the distance left, and to take its turn without sliding.
    const float steer = std::abs(off) < AlignedAngle
                            ? 0.0f
                            : std::clamp(off / spec_.max_steer_angle, -1.0f, 1.0f);
    const float stopping = std::sqrt(spec_.braking * left);
    float speed = std::min(spec_.max_speed, stopping);
    if (steer != 0.0f) {
        const float arc = spec_.wheelbase / std::tan(std::abs(steer) * spec_.max_steer_angle);
        speed = std::min(speed, std::sqrt(spec_.grip * arc));
    }
    return {speed / spec_.max_speed, steer};
}

void WheeledDrive::on_blocked() {
    state_.speed = 0.0f;
    state_.turn_rate = 0.0f;
}

} // namespace world
