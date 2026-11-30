#include "scene/world/core/systems/vehicle_drive_system.hpp"

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/vehicle_drive.hpp"

namespace world {

void VehicleDriveSystem::update(float delta_time) {
    registry_.each<TrackedDrive>([&](core::EntityId id, TrackedDrive& drive) {
        DriveControl control;
        if (carries_player(registry_, id)) {
            if (const DriveControl* player = registry_.get<DriveControl>(id)) {
                control = *player;
            }
        } else if (is_crewed(registry_, id)) {
            if (const Mover* mover = registry_.get<Mover>(id)) {
                control = control_towards(drive, mover->direction);
            }
        }
        step_drive(drive, control, delta_time);
        if (Facing* facing = registry_.get<Facing>(id)) {
            facing->direction = facing_of(heading_vector(drive));
        }
    });
}

} // namespace world
