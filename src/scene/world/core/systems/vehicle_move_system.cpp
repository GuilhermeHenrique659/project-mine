#include "scene/world/core/systems/vehicle_move_system.hpp"

#include <cmath>

#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/position.hpp"

namespace world {

void VehicleMoveSystem::update(float delta_time) {
    registry_.each<Drive, Position>([&](core::EntityId, Drive& drive, Position& position) {
        if (!drive.strategy) {
            return;
        }
        const WorldPoint velocity = drive.strategy->velocity();
        const WorldPoint step{velocity.x * delta_time, velocity.y * delta_time};
        const float wanted = std::hypot(step.x, step.y);
        if (wanted == 0.0f) {
            return;
        }
        const WorldPoint from = position.point;
        position.point = terrain_ != nullptr
                             ? slide(registry_, *terrain_, from, step, VehicleRadius)
                             : WorldPoint{from.x + step.x, from.y + step.y};
        // Stopped by an obstacle: the drive reacts its own way.
        const float moved = std::hypot(position.point.x - from.x, position.point.y - from.y);
        if (moved < wanted / 2.0f) {
            drive.strategy->on_blocked();
        }
    });
}

} // namespace world
