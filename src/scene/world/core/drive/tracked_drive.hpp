#pragma once

#include "scene/world/core/drive/vehicle_drive.hpp"

namespace world {

// How a tracked vehicle (a tank) handles: each track reaches at most `max_speed`
// (tiles/s), gains speed at `acceleration` and loses it at `braking` (tiles/s^2).
// `track_gauge` (tiles) is the distance between the tracks: the narrower, the faster it
// turns. `grip` (tiles/s^2) is the tracks' traction: the most they change the vehicle's
// velocity per second, in any direction, so after the hull swings at speed it keeps going
// its old way and the tracks bend its path round gradually (it drifts). `turn_response`
// (1/s) is how fast its turning speed follows what the tracks ask for, so it starts and
// stops turning smoothly.
struct TrackedDriveSpec {
    float max_speed = 1.0f;
    float acceleration = 1.0f;
    float braking = 1.0f;
    float track_gauge = 1.0f;
    float grip = 100.0f;
    float turn_response = 4.0f;
};

// The moving state of a tracked vehicle. `heading` is the world angle (radians) the hull
// points to; `left` and `right` the track speeds (tiles/s); `velocity` (world, tiles/s)
// how it actually moves; `turn_rate` (radians/s, positive clockwise on screen) how fast it
// actually turns.
struct TrackedState {
    float heading = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
    WorldPoint velocity{};
    float turn_rate = 0.0f;
};

// The drive of a vehicle on two tracks, each pushing its side forward or back at its own
// speed: both forward drive it ahead, both back reverse it, one forward and one back spin
// it in place.
//
// step(): each track speeds towards its target (left = throttle + steer, right = throttle
// - steer, clamped to [-1, 1], times max_speed) at the acceleration, or slows at the
// braking when the target is slower or the other way. The turn rate eases towards
// (left - right) / track_gauge at turn_response and turns the heading; the velocity heads
// for the tracks' mean speed along the heading, changing by at most the grip per second,
// so a swing at speed drifts.
// control_towards(): steers towards the direction and throttles ahead only once it is
// roughly in front (none when it is more than a right angle away).
// on_blocked(): the momentum and the tracks' common speed are gone, the turn stays.
class TrackedDrive final : public VehicleDrive {
public:
    explicit TrackedDrive(TrackedDriveSpec spec, TrackedState state = {})
        : spec_(spec), state_(state) {}

    void step(DriveControl control, float delta_time) override;
    WorldPoint velocity() const override { return state_.velocity; }
    WorldPoint forward() const override;
    DriveControl control_towards(WorldPoint direction) const override;
    void on_blocked() override;

    const TrackedState& state() const { return state_; }

private:
    // About how long (s) it takes to stop turning at full rate.
    float turn_stop_time() const;

    TrackedDriveSpec spec_;
    TrackedState state_;
};

} // namespace world
