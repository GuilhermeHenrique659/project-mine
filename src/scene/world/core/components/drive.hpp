#pragma once

namespace world {

// What the driver of a vehicle asks for, each in [-1, 1]: `throttle` +1 full ahead, -1 full
// reverse; `steer` +1 turns clockwise on screen, -1 counter-clockwise. The player writes it
// (PlayerInputSystem); for a unit-driven vehicle the VehicleDriveSystem derives it.
struct DriveControl {
    float throttle = 0.0f;
    float steer = 0.0f;
};

// How a tracked vehicle (a tank) handles: each track reaches at most `max_speed`
// (tiles/s), gains speed at `acceleration` and loses it at `braking` (tiles/s^2).
// `track_gauge` (tiles) is the distance between the tracks: the narrower, the faster it
// turns.
struct TrackedDriveSpec {
    float max_speed = 1.0f;
    float acceleration = 1.0f;
    float braking = 1.0f;
    float track_gauge = 1.0f;
};

// A vehicle moved by two tracks (see step_drive): each track pushes its side forward or
// back at its own speed. Both forward drive it ahead, both back reverse it, one forward
// and one back spin it in place. `heading` is the world angle (radians) it points to;
// `left` and `right` are the current track speeds (tiles/s). Not saved.
struct TrackedDrive {
    TrackedDriveSpec spec;
    float heading = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
};

} // namespace world
