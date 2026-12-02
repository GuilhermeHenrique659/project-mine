#pragma once

#include "scene/world/core/drive/vehicle_drive.hpp"

namespace world {

// How a tracked vehicle (a tank) handles: each track reaches at most `max_speed`
// (tiles/s), gains speed at `acceleration` and loses it at `braking` (tiles/s^2).
// `track_gauge` (tiles) is the distance between the tracks: the narrower, the faster it
// turns. `turn_response` (1/s) is how fast its turning speed follows what the tracks ask
// for, so it starts and stops turning smoothly. `pivot_braking` (tiles/s^2) is how fast
// the tracks lose the difference between them once the driver stops steering: skidding
// sideways grinds a turn to a halt much sooner than the hull's momentum runs out.
struct TrackedDriveSpec {
    float max_speed = 1.0f;
    float acceleration = 1.0f;
    float braking = 1.0f;
    float track_gauge = 1.0f;
    float turn_response = 4.0f;
    float pivot_braking = 100.0f;
};

// The moving state of a tracked vehicle. `heading` is the world angle (radians) the hull
// points to; `left` and `right` the track speeds (tiles/s); `turn_rate` (radians/s,
// positive clockwise on screen) how fast it actually turns.
struct TrackedState {
    float heading = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
    float turn_rate = 0.0f;
};

// The drive of a vehicle on two tracks, each pushing its side forward or back at its own
// speed: both forward drive it ahead, both back reverse it, one forward and one back spin
// it in place.
//
// step(): each track has a target (left = throttle + steer, right = throttle - steer,
// clamped to [-1, 1], times max_speed). Their common speed (the mean) heads for the
// targets' mean at the acceleration, or slows at the braking; their difference (half of
// left - right) heads for the targets' difference at the acceleration while it grows the
// way it turns, and drops at the pivot_braking otherwise. The turn rate eases towards
// (left - right) / track_gauge at turn_response and turns the heading. The vehicle only
// ever moves where the hull points: velocity() is the heading times the tracks' mean
// speed, so there is no sideways slide.
// control_towards(): steers towards the direction and throttles ahead only once it is
// roughly in front (none when it is more than a right angle away).
// on_blocked(): the tracks' common speed is gone, the turn stays.
class TrackedDrive final : public VehicleDrive {
public:
    explicit TrackedDrive(TrackedDriveSpec spec, TrackedState state = {})
        : spec_(spec), state_(state) {}

    void step(DriveControl control, float delta_time) override;
    WorldPoint velocity() const override;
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
