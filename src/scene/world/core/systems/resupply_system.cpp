#include "scene/world/core/systems/resupply_system.hpp"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/selection.hpp"
#include "scene/world/core/systems/shoot_system.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/systems/path_follow_system.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/pathfinding/pathfinder.hpp"

namespace world {

namespace {

// The free tiles touching a building's footprint (its first ring), row by row.
std::vector<TileCoord> tiles_around(const Building& building, const BlockedFn& is_blocked) {
    std::vector<TileCoord> tiles;
    const int left = building.tile.x - 1;
    const int top = building.tile.y - 1;
    const int right = building.tile.x + building.size.width;
    const int bottom = building.tile.y + building.size.height;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            const bool border = x == left || x == right || y == top || y == bottom;
            if (border && !is_blocked({x, y})) {
                tiles.push_back({x, y});
            }
        }
    }
    return tiles;
}

int distance_squared(TileCoord a, TileCoord b) {
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

// Whether the soldier lacks a weapon or ammo.
bool needs_supplies(const SolidInventory& soldier) {
    return soldier.count(items::Weapon) == 0 || soldier.count(items::Ammo) == 0;
}

// Whether `supply` holds something the soldier lacks.
bool has_what_is_missing(const SolidInventory& supply, const SolidInventory& soldier) {
    return (soldier.count(items::Weapon) == 0 && supply.count(items::Weapon) > 0) ||
           (soldier.count(items::Ammo) < items::Ammo.max_stack && supply.count(items::Ammo) > 0);
}

// One weapon when the soldier holds none, then ammo up to one full stack.
void take_supplies(SolidInventory& supply, SolidInventory& soldier) {
    if (soldier.count(items::Weapon) == 0) {
        transfer_items(supply, soldier, items::Weapon, 1);
    }
    const int missing = items::Ammo.max_stack - soldier.count(items::Ammo);
    if (missing > 0) {
        transfer_items(supply, soldier, items::Ammo, missing);
    }
}

template <typename Fn>
void each_supply(const core::Registry& registry, Fn&& fn) {
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<Supply>(entity.id)) {
            fn(entity.id);
        }
    }
}

bool is_finished_supply_of(const core::Registry& registry, core::EntityId supply, core::EntityId unit) {
    return registry.has<Building>(supply) && registry.has<Supply>(supply) &&
           !registry.has<ConstructionSite>(supply) && same_faction(registry, supply, unit);
}

// Whether a vehicle's own weapon fires Ammo (Weapon items it hauls as cargo do not count).
bool is_armed(const core::Registry& registry, core::EntityId vehicle) {
    return registry.has<MountedWeapon>(vehicle);
}

// Whether a Supply can serve this vehicle at all: a Diesel tank, or Ammo slots for an armed one.
bool supplies_vehicle(const core::Registry& registry, core::EntityId supply, core::EntityId vehicle) {
    const auto* liquid = registry.get<LiquidInventory>(supply);
    return (liquid != nullptr && liquid->capacity() > 0) ||
           (is_armed(registry, vehicle) && registry.has<SolidInventory>(supply));
}

// Whether `supply` holds Diesel the vehicle's tank has room for, or Ammo an armed vehicle lacks.
bool has_what_vehicle_lacks(const core::Registry& registry, core::EntityId supply, core::EntityId vehicle) {
    const auto* liquid = registry.get<LiquidInventory>(supply);
    const auto* fuel = registry.get<FuelTank>(vehicle);
    if (liquid != nullptr && fuel != nullptr && liquid->count(items::Diesel) > 0 &&
        fuel->amount() < fuel->capacity()) {
        return true;
    }
    const auto* stock = registry.get<SolidInventory>(supply);
    const auto* cargo = registry.get<SolidInventory>(vehicle);
    return is_armed(registry, vehicle) && stock != nullptr && cargo != nullptr &&
           stock->count(items::Ammo) > 0 && cargo->count(items::Ammo) < items::Ammo.max_stack;
}

// How far (in tiles) the vehicle can still drive; unlimited without a tank or burn rate.
float fuel_range(const core::Registry& registry, core::EntityId vehicle) {
    const auto* fuel = registry.get<FuelTank>(vehicle);
    if (fuel == nullptr || fuel->per_tile <= 0.0f) {
        return -1.0f;
    }
    return static_cast<float>(fuel->amount()) / fuel->per_tile;
}

// How close a unit must stop to take supplies: a vehicle arrives within VehicleArriveReach of
// its goal tile (a corner tile's centre is ~0.71 from the footprint) and may coast a little.
float reach_of(const core::Registry& registry, core::EntityId unit) {
    return registry.has<Vehicle>(unit) ? SupplyReach + VehicleArriveReach + 0.5f : SupplyReach;
}

} // namespace

bool lacks_fuel(const core::Registry& registry, core::EntityId vehicle) {
    const auto* fuel = registry.get<FuelTank>(vehicle);
    return fuel != nullptr && static_cast<float>(fuel->amount()) < LowFuelFraction * static_cast<float>(fuel->capacity());
}

bool lacks_ammo(const core::Registry& registry, core::EntityId vehicle) {
    const auto* cargo = registry.get<SolidInventory>(vehicle);
    return cargo != nullptr && is_armed(registry, vehicle) && cargo->count(items::Ammo) == 0;
}

core::EntityId nearest_supply_for(const core::Registry& registry, core::EntityId vehicle) {
    const auto* position = registry.get<Position>(vehicle);
    if (position == nullptr) {
        return 0;
    }
    const bool fuel_wanted = lacks_fuel(registry, vehicle);
    const bool ammo_wanted = lacks_ammo(registry, vehicle);
    const float range = fuel_range(registry, vehicle);
    core::EntityId nearest = 0;
    float best = 0.0f;
    each_supply(registry, [&](core::EntityId id) {
        if (!is_finished_supply_of(registry, id, vehicle)) {
            return;
        }
        const auto* liquid = registry.get<LiquidInventory>(id);
        const auto* solid = registry.get<SolidInventory>(id);
        const bool has_diesel = liquid != nullptr && liquid->count(items::Diesel) > 0;
        const bool has_ammo = solid != nullptr && solid->count(items::Ammo) > 0;
        if (!((fuel_wanted && has_diesel) || (ammo_wanted && has_ammo))) {
            return;
        }
        const float distance = distance_to_building(registry, id, position->point);
        if (range >= 0.0f && distance > range) {
            return;
        }
        if (nearest == 0 || distance < best) {
            nearest = id;
            best = distance;
        }
    });
    return nearest;
}

core::EntityId supply_in_reach(const core::Registry& registry, core::EntityId vehicle) {
    const auto* position = registry.get<Position>(vehicle);
    if (position == nullptr) {
        return 0;
    }
    core::EntityId nearest = 0;
    float best = SupplyReach;
    each_supply(registry, [&](core::EntityId id) {
        if (!is_finished_supply_of(registry, id, vehicle) || !has_what_vehicle_lacks(registry, id, vehicle)) {
            return;
        }
        const float distance = distance_to_building(registry, id, position->point);
        if (distance <= best) {
            nearest = id;
            best = distance;
        }
    });
    return nearest;
}

bool can_resupply_vehicle(const core::Registry& registry, core::EntityId vehicle) {
    return carries_player(registry, vehicle) && supply_in_reach(registry, vehicle) != 0;
}

void resupply_vehicle(core::Registry& registry, core::EntityId vehicle, core::EntityId supply) {
    if (auto* liquid = registry.get<LiquidInventory>(supply)) {
        refuel(registry, vehicle, *liquid);
    }
    auto* stock = registry.get<SolidInventory>(supply);
    auto* cargo = registry.get<SolidInventory>(vehicle);
    if (!is_armed(registry, vehicle) || stock == nullptr || cargo == nullptr) {
        return;
    }
    const int missing = items::Ammo.max_stack - cargo->count(items::Ammo);
    if (missing > 0) {
        transfer_items(*stock, *cargo, items::Ammo, missing);
    }
}

ResupplySystem::ResupplySystem(core::Registry& registry, event::EventBus& bus,
                               const Terrain& terrain)
    : registry_(registry),
      terrain_(terrain),
      subscription_(event::subscribe_scoped<UnitsResupplyRequested>(
          bus, [this](const UnitsResupplyRequested& request) { order(request); })),
      move_subscription_(event::subscribe_scoped<UnitsMoveRequested>(
          bus, [this](const UnitsMoveRequested& request) {
              for (const core::EntityId id : request.units) {
                  registry_.remove<ResupplyOrder>(id);
              }
          })),
      vehicle_subscription_(event::subscribe_scoped<VehicleResupplyRequested>(
          bus, [this](const VehicleResupplyRequested& request) { resupply_player_vehicle(request); })) {}

void ResupplySystem::resupply_player_vehicle(const VehicleResupplyRequested& request) {
    if (!can_resupply_vehicle(registry_, request.vehicle)) {
        return;
    }
    resupply_vehicle(registry_, request.vehicle, supply_in_reach(registry_, request.vehicle));
}

bool ResupplySystem::is_blocked(TileCoord tile) const {
    return building_at(registry_, tile) != 0 || terrain_.tile_at(tile) == TileType::Water;
}

void ResupplySystem::order(const UnitsResupplyRequested& request) {
    if (!registry_.has<Building>(request.supply) || !registry_.has<Supply>(request.supply)) {
        return;
    }
    for (const core::EntityId id : request.units) {
        if (!registry_.has<Position>(id) || !same_faction(registry_, id, request.supply)) {
            continue;
        }
        if (registry_.has<Vehicle>(id)) {
            if (takes_orders(registry_, id) && supplies_vehicle(registry_, request.supply, id)) {
                send(id, request.supply);
            }
            continue;
        }
        if (registry_.has<Soldier>(id)) {
            send(id, request.supply);
        }
    }
}

void ResupplySystem::send(core::EntityId soldier, core::EntityId supply) {
    const WorldPoint point = registry_.get<Position>(soldier)->point;
    registry_.remove<PathFollower>(soldier);
    registry_.add(soldier, ResupplyOrder{supply});
    if (distance_to_building(registry_, supply, point) <= reach_of(registry_, soldier)) {
        return;
    }
    const BlockedFn blocked = [this](TileCoord tile) { return is_blocked(tile); };
    const TileCoord start = tile_containing(point);
    // The nearest free tile beside the building; update() drops the order without a path.
    std::vector<TileCoord> goals = tiles_around(*registry_.get<Building>(supply), blocked);
    std::sort(goals.begin(), goals.end(), [start](TileCoord a, TileCoord b) {
        return distance_squared(start, a) < distance_squared(start, b);
    });
    for (const TileCoord goal : goals) {
        auto path = find_path(start, goal, blocked);
        if (path) {
            registry_.add(soldier, PathFollower{std::move(*path)});
            return;
        }
    }
}

core::EntityId ResupplySystem::nearest_supply(core::EntityId soldier, WorldPoint point,
                                              const SolidInventory& carried) const {
    core::EntityId nearest = 0;
    float best = 0.0f;
    registry_.each<Supply, SolidInventory>([&](core::EntityId id, const Supply&, const SolidInventory& stock) {
        if (!registry_.has<Building>(id) || registry_.has<ConstructionSite>(id) ||
            !same_faction(registry_, id, soldier) || !has_what_is_missing(stock, carried)) {
            return;
        }
        const float distance = distance_to_building(registry_, id, point);
        if (nearest == 0 || distance < best) {
            nearest = id;
            best = distance;
        }
    });
    return nearest;
}

void ResupplySystem::seek_supplies() {
    std::vector<std::pair<core::EntityId, core::EntityId>> sends;
    registry_.each<Soldier, Position, SolidInventory>(
        [&](core::EntityId id, const Soldier&, const Position& position, const SolidInventory& carried) {
            if (registry_.has<ResupplyOrder>(id) || registry_.has<PathFollower>(id) ||
                !needs_supplies(carried)) {
                return;
            }
            if (const core::EntityId supply = nearest_supply(id, position.point, carried)) {
                sends.emplace_back(id, supply);
            }
        });
    // Vehicles the units drive: low on fuel or out of ammo.
    registry_.each<Vehicle, Position>([&](core::EntityId id, const Vehicle&, const Position&) {
        if (!takes_orders(registry_, id) || registry_.has<ResupplyOrder>(id) ||
            registry_.has<PathFollower>(id) || registry_.has<AttackOrder>(id)) {
            return;
        }
        // An empty tank cannot drive there; sending it would leave a stuck order and path.
        if (const auto* fuel = registry_.get<FuelTank>(id); fuel != nullptr && fuel->empty()) {
            return;
        }
        if (const core::EntityId supply = nearest_supply_for(registry_, id)) {
            sends.emplace_back(id, supply);
        }
    });
    for (const auto& [soldier, supply] : sends) {
        send(soldier, supply);
    }
}

void ResupplySystem::update(float delta_time) {
    std::vector<core::EntityId> done;
    registry_.each<ResupplyOrder, Position, SolidInventory>(
        [&](core::EntityId id, ResupplyOrder& order, Position& position, SolidInventory& carried) {
            if (registry_.has<PathFollower>(id)) {
                return;
            }
            done.push_back(id);
            auto* supply = registry_.get<SolidInventory>(order.supply);
            if (supply == nullptr || !registry_.has<Supply>(order.supply) ||
                registry_.has<ConstructionSite>(order.supply) ||
                distance_to_building(registry_, order.supply, position.point) > reach_of(registry_, id)) {
                return;
            }
            if (registry_.has<Vehicle>(id)) {
                resupply_vehicle(registry_, id, order.supply);
                return;
            }
            take_supplies(*supply, carried);
        });
    for (const core::EntityId id : done) {
        registry_.remove<ResupplyOrder>(id);
    }
    since_search_ += delta_time;
    if (since_search_ < AutoResupplyInterval) {
        return;
    }
    since_search_ -= AutoResupplyInterval;
    seek_supplies();
}

} // namespace world
