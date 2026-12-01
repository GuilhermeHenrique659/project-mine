#pragma once

#include "core/registry.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Steps the drive strategy (Drive, see VehicleDrive) of every vehicle. Who drives
// decides the control: the player's DriveControl when the player sits inside (written by
// the PlayerInputSystem), the drive's control_towards() the vehicle's Mover direction (set
// by its path or move order) when only units do, and none when it is empty, so it slows to
// a stop its own way. The vehicle's Facing follows the drive's forward(), and its
// Character state is Moving while it rolls faster than RollingSpeed (else Idle), so its
// sheet plays "drive" only then. Run it after the systems that set
// directions and before the CharacterMoveSystem, which moves it by the drive's velocity.
class VehicleDriveSystem : public System {
public:
    explicit VehicleDriveSystem(core::Registry& registry) : registry_(registry) {}

    void update(float delta_time) override;

    // Slower than this (tiles/s) a vehicle counts as parked.
    static constexpr float RollingSpeed = 0.05f;

private:
    core::Registry& registry_;
};

} // namespace world
