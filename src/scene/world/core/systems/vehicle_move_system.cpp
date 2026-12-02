#include "scene/world/core/systems/vehicle_move_system.hpp"

#include <cmath>

#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

void VehicleMoveSystem::update(float delta_time) {
    registry_.each<Drive, Position>([&](core::EntityId id, Drive& drive, Position& position) {
        if (!drive.strategy) {
            return;
        }
        const WorldPoint velocity = drive.strategy->velocity();
        const WorldPoint step{velocity.x * delta_time, velocity.y * delta_time};
        const float wanted = length(step);
        if (wanted == 0.0f) {
            return;
        }
        const WorldPoint from = position.point;
        const float radius = body_radius_of(registry_, id, VehicleRadius);
        position.point = terrain_ != nullptr
                             ? slide(registry_, *terrain_, from, step, radius)
                             : WorldPoint{from.x + step.x, from.y + step.y};
        // Stopped by an obstacle: the drive reacts its own way.
        const float moved = distance(from, position.point);
        // The fuel burns by the ground actually covered, not the ground asked for.
        if (FuelTank* fuel = registry_.get<FuelTank>(id)) {
            burn_fuel(*fuel, moved);
        }
        if (moved < wanted / 2.0f) {
            drive.strategy->on_blocked();
        }
    });
}

} // namespace world
