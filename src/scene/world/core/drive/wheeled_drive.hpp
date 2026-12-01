#pragma once

#include "scene/world/core/drive/vehicle_drive.hpp"

namespace world {

// How a wheeled vehicle (a truck) handles: it reaches at most `max_speed` ahead and
// `reverse_speed` back (tiles/s), gains speed at `acceleration` and loses it at `braking`
// (tiles/s^2). `wheelbase` (tiles) is the distance between its axles and
// `max_steer_angle` (radians) how far its front wheels turn: together they set its
// tightest turn, a circle of radius wheelbase / tan(max_steer_angle). `steer_rate`
// (radians/s) is how fast the wheels swing to where the driver steers. `grip`
// (tiles/s^2) is the tyres' traction: the most they change the vehicle's velocity per
// second, so a sharp turn taken too fast slides wide.
struct WheeledDriveSpec {
    float max_speed = 1.0f;
    float reverse_speed = 1.0f;
    float acceleration = 1.0f;
    float braking = 1.0f;
    float wheelbase = 1.0f;
    float max_steer_angle = 0.6f;
    float steer_rate = 3.0f;
    float grip = 100.0f;
};

// The moving state of a wheeled vehicle. `heading` is the world angle (radians) the body
// points to; `speed` (tiles/s) how fast the wheels roll it along the heading (negative in
// reverse); `steer_angle` (radians, positive clockwise on screen) where the front wheels
// point; `velocity` (world, tiles/s) how it actually moves.
struct WheeledState {
    float heading = 0.0f;
    float speed = 0.0f;
    float steer_angle = 0.0f;
    WorldPoint velocity{};
};

// The drive of a vehicle on wheels, steered by turning its front wheels: unlike a tank it
// cannot turn on the spot, only along an arc while it rolls, and in reverse the same
// steering turns it the other way.
//
// step(): the speed heads for throttle times max_speed (reverse_speed backwards) at the
// acceleration, or slows at the braking; the wheels swing towards steer times
// max_steer_angle at steer_rate; the heading turns at speed * tan(steer_angle) /
// wheelbase (the bicycle model: none while standing); the velocity heads for the speed
// along the heading, changing by at most the grip per second.
// control_towards(): drives forward along an arc to a direction ahead; one far behind, or
// too close at the side for its tightest turn to reach, it backs up while steering the
// other way, swinging its nose round (a three-point turn), until it roughly faces it.
// on_blocked(): it stops dead; the wheels stay where they point.
class WheeledDrive final : public VehicleDrive {
public:
    explicit WheeledDrive(WheeledDriveSpec spec, WheeledState state = {})
        : spec_(spec), state_(state) {}

    void step(DriveControl control, float delta_time) override;
    WorldPoint velocity() const override { return state_.velocity; }
    WorldPoint forward() const override;
    DriveControl control_towards(WorldPoint direction) const override;
    void on_blocked() override;

    const WheeledState& state() const { return state_; }

    // The radius (tiles) of its tightest turn.
    float turn_radius() const;

private:
    WheeledDriveSpec spec_;
    WheeledState state_;
};

} // namespace world
