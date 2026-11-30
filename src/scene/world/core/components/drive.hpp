#pragma once

#include <memory>

#include "scene/world/core/drive/vehicle_drive.hpp"

namespace world {

// Makes a vehicle move by its type's physics: `strategy` (a TrackedDrive for a tank, ...)
// is stepped by the VehicleDriveSystem and moved by the VehicleMoveSystem. Entities with a
// Drive are not walked by the CharacterMoveSystem. Not saved (a loaded vehicle gets a new
// one from its archetype, at rest).
struct Drive {
    std::unique_ptr<VehicleDrive> strategy;
};

} // namespace world
