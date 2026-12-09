#include "scene/world/core/entities/vehicle.hpp"

#include <algorithm>

#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/selected.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/unit.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

core::EntityId spawn_vehicle(core::Registry& registry, std::string label, WorldPoint position,
                             const VehicleSpec& spec) {
    const core::EntityId id = spawn_unit(registry, std::move(label), position);
    // A vehicle carries people, it does not build.
    registry.remove<Builder>(id);
    registry.add(id, Vehicle{spec.seats, {}, spec.sprite, spec.body_radius});
    registry.add(id, Mover{spec.speed});
    registry.add(id, DriveControl{});
    registry.add(id, Health{spec.health, spec.health});
    registry.add(id, SolidInventory{spec.inventory_slots});
    // A spec without fuel fields gets no tank (a 0-capacity tank would be empty for good).
    if (spec.fuel_capacity > 0) {
        registry.add(id, FuelTank{spec.fuel_capacity, spec.fuel_per_tile});
    }
    return id;
}

bool board(core::Registry& registry, core::EntityId vehicle_id, core::EntityId passenger) {
    Vehicle* vehicle = registry.get<Vehicle>(vehicle_id);
    if (vehicle == nullptr || vehicle_id == passenger || registry.has<Vehicle>(passenger) ||
        registry.has<Passenger>(passenger) || vehicle->passengers.size() >= vehicle->seats ||
        !same_faction(registry, vehicle_id, passenger)) {
        return false;
    }
    vehicle->passengers.push_back(passenger);
    registry.add(passenger, Passenger{vehicle_id});
    // Whatever it was doing on foot is over.
    registry.remove<PathFollower>(passenger);
    registry.remove<AttackOrder>(passenger);
    registry.remove<ResupplyOrder>(passenger);
    registry.remove<BoardOrder>(passenger);
    registry.remove<AugmentOrder>(passenger);
    registry.remove<Selected>(passenger);
    if (Mover* mover = registry.get<Mover>(passenger)) {
        mover->direction = {};
    }
    return true;
}

void leave(core::Registry& registry, core::EntityId passenger) {
    const Passenger* seat = registry.get<Passenger>(passenger);
    if (seat == nullptr) {
        return;
    }
    if (Vehicle* vehicle = registry.get<Vehicle>(seat->vehicle)) {
        std::erase(vehicle->passengers, passenger);
    }
    registry.remove<Passenger>(passenger);
}

bool is_crewed(const core::Registry& registry, core::EntityId vehicle) {
    const Vehicle* found = registry.get<Vehicle>(vehicle);
    return found != nullptr && !found->passengers.empty();
}

bool carries_player(const core::Registry& registry, core::EntityId vehicle) {
    const Vehicle* found = registry.get<Vehicle>(vehicle);
    if (found == nullptr) {
        return false;
    }
    return std::any_of(found->passengers.begin(), found->passengers.end(),
                       [&](core::EntityId id) { return registry.has<PlayerControlled>(id); });
}

float body_radius_of(const core::Registry& registry, core::EntityId id, float fallback) {
    const Vehicle* vehicle = registry.get<Vehicle>(id);
    return vehicle != nullptr ? vehicle->body_radius : fallback;
}

core::EntityId vehicle_at(const core::Registry& registry, TileCoord tile) {
    for (const core::Entity& entity : registry.entities()) {
        const auto* position = registry.get<Position>(entity.id);
        const auto* vehicle = registry.get<Vehicle>(entity.id);
        if (position == nullptr || vehicle == nullptr) {
            continue;
        }
        // Any tile its hull covers, not only the one its centre is on.
        const float reach = vehicle->body_radius;
        const WorldPoint at = position->point;
        const TileCoord low = tile_containing({at.x - reach, at.y - reach});
        const TileCoord high = tile_containing({at.x + reach, at.y + reach});
        if (tile.x >= low.x && tile.x <= high.x && tile.y >= low.y && tile.y <= high.y) {
            return entity.id;
        }
    }
    return 0;
}

core::EntityId nearest_vehicle(const core::Registry& registry, WorldPoint point, float reach, FactionId faction) {
    core::EntityId nearest = 0;
    float best = reach;
    for (const core::Entity& entity : registry.entities()) {
        const auto* position = registry.get<Position>(entity.id);
        if (position == nullptr || !registry.has<Vehicle>(entity.id) || owner_of(registry, entity.id) != faction) {
            continue;
        }
        const float away = distance(point, position->point);
        if (away <= best) {
            best = away;
            nearest = entity.id;
        }
    }
    return nearest;
}

} // namespace world
