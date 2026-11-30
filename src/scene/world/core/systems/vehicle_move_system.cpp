#include "scene/world/core/systems/vehicle_move_system.hpp"

#include <cmath>

#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/vehicle_drive.hpp"

namespace world {

void VehicleMoveSystem::update(float delta_time) {
    registry_.each<TrackedDrive, Position>(
        [&](core::EntityId, TrackedDrive& drive, Position& position) {
            const WorldPoint velocity = velocity_of(drive);
            const WorldPoint step{velocity.x * delta_time, velocity.y * delta_time};
            const float wanted = std::hypot(step.x, step.y);
            if (wanted == 0.0f) {
                return;
            }
            const WorldPoint from = position.point;
            position.point =
                terrain_ != nullptr
                    ? slide(registry_, *terrain_, from, step, VehicleRadius)
                    : WorldPoint{from.x + step.x, from.y + step.y};
            // Driving into an obstacle kills the forward (or backward) speed; the turn stays.
            const float moved = std::hypot(position.point.x - from.x, position.point.y - from.y);
            if (moved >= wanted / 2.0f) {
                return;
            }
            const float mean = (drive.left + drive.right) / 2.0f;
            drive.left -= mean;
            drive.right -= mean;
        });
}

} // namespace world
