#pragma once

#include "scene/world/core/isometric.hpp"

namespace world {

// What the driver of a vehicle asks for, each in [-1, 1]: `throttle` +1 full ahead, -1 full
// reverse; `steer` +1 turns clockwise on screen, -1 counter-clockwise. The player writes it
// (PlayerInputSystem); for a unit-driven vehicle the VehicleDriveSystem asks the drive
// (VehicleDrive::control_towards).
struct DriveControl {
    float throttle = 0.0f;
    float steer = 0.0f;
};

// How one type of vehicle moves: the strategy behind a Drive component. Each type keeps
// its own physics and state (what pushes it, its momentum, how it turns); the systems only
// talk to it through this interface. A new type of vehicle is a new implementation (see
// TrackedDrive), given to the vehicle when it is spawned.
class VehicleDrive {
public:
    virtual ~VehicleDrive() = default;

    // Advances the physics by `delta_time` seconds under the driver's `control` (none when
    // the vehicle is empty, so it slows to a stop its own way).
    virtual void step(DriveControl control, float delta_time) = 0;

    // How it moves now, in world tiles/s (the VehicleMoveSystem moves it by this).
    virtual WorldPoint velocity() const = 0;

    // The unit world direction its body points to (its Facing follows it).
    virtual WorldPoint forward() const = 0;

    // The control a unit driver gives to head along world `direction` (not normalized; zero
    // = none), for vehicles ordered around instead of driven by the player.
    virtual DriveControl control_towards(WorldPoint direction) const = 0;

    // It drove into an obstacle and was stopped there (the VehicleMoveSystem tells it).
    virtual void on_blocked() = 0;
};

} // namespace world
