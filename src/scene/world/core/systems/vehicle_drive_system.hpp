#pragma once

#include "core/registry.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Runs the drive of every vehicle with a TrackedDrive (see step_drive). Who drives
// decides the control: the player's DriveControl when the player sits inside (written by
// the PlayerInputSystem), the vehicle's Mover direction (set by its path or move order)
// when only units do (see control_towards), and none when it is empty, so it brakes to a
// stop. The vehicle's Facing follows its heading. Run it after the systems that set
// directions and before the CharacterMoveSystem, which moves it by its track speed.
class VehicleDriveSystem : public System {
public:
    explicit VehicleDriveSystem(core::Registry& registry) : registry_(registry) {}

    void update(float delta_time) override;

private:
    core::Registry& registry_;
};

} // namespace world
