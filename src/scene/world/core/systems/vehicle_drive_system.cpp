#include "scene/world/core/systems/vehicle_drive_system.hpp"

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

void VehicleDriveSystem::update(float delta_time) {
    registry_.each<Drive>([&](core::EntityId id, Drive& drive) {
        if (!drive.strategy) {
            return;
        }
        VehicleDrive& vehicle = *drive.strategy;
        DriveControl control;
        if (carries_player(registry_, id)) {
            if (const DriveControl* player = registry_.get<DriveControl>(id)) {
                control = *player;
            }
        } else if (is_crewed(registry_, id)) {
            if (const Mover* mover = registry_.get<Mover>(id)) {
                control = vehicle.control_towards(mover->direction);
            }
        }
        vehicle.step(control, delta_time);
        if (Facing* facing = registry_.get<Facing>(id)) {
            facing->degrees = facing_of(vehicle.forward());
        }
    });
}

} // namespace world
