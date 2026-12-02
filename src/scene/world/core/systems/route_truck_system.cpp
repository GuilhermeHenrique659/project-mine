#include "scene/world/core/systems/route_truck_system.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/events/vehicle_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/hauling.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/resupply_system.hpp"

namespace world {

std::optional<RouteCargo> truck_cargo(const core::Registry& registry, core::EntityId vehicle) {
    if (!registry.has<Vehicle>(vehicle)) {
        return std::nullopt;
    }
    const auto* liquid = registry.get<LiquidInventory>(vehicle);
    if (liquid != nullptr && liquid->capacity() > 0) {
        return RouteCargo::Liquid;
    }
    const auto* solid = registry.get<SolidInventory>(vehicle);
    if (solid != nullptr && solid->capacity() > 0 && !registry.has<MountedWeapon>(vehicle)) {
        return RouteCargo::Solid;
    }
    return std::nullopt;
}

namespace {

int units_in(const SolidInventory& inventory) {
    int total = 0;
    for (const auto& slot : inventory.slots()) {
        total += slot ? slot->count : 0;
    }
    return total;
}

int units_in(const LiquidInventory& inventory) {
    int total = 0;
    for (const Tank& tank : inventory.tanks()) {
        total += tank.amount;
    }
    return total;
}

// Runs `unloading` then `loading` on the carrier and returns the units that moved in all.
template <typename Inventory, typename Unloading, typename Loading>
int moved_units(const Inventory& carried, bool receives, bool sends, Unloading unloading,
                Loading loading) {
    const int before = units_in(carried);
    if (receives) {
        unloading();
    }
    const int between = units_in(carried);
    if (sends) {
        loading();
    }
    return (before - between) + (units_in(carried) - between);
}

} // namespace

RouteTruckSystem::RouteTruckSystem(core::Registry& registry, event::EventBus& bus,
                                   const RouteNetwork& network)
    : registry_(registry),
      bus_(bus),
      network_(network),
      trucks_subscription_(event::subscribe_scoped<TruckHaulersRequested>(
          bus,
          [this](const TruckHaulersRequested& request) {
              for (int i = 0; i < std::abs(request.delta); ++i) {
                  if (request.delta > 0) {
                      assign(request.route, request.mode);
                  } else {
                      release(request.route);
                  }
              }
          })),
      mode_subscription_(event::subscribe_scoped<HaulModeRequested>(
          bus, [this](const HaulModeRequested& request) {
              registry_.each<RouteTruck>([&](core::EntityId, RouteTruck& truck) {
                  if (truck.route == request.route) {
                      truck.mode = request.mode;
                  }
              });
          })) {}

void RouteTruckSystem::assign(RouteKey route, HaulMode mode) {
    const Route* found = network_.find(route);
    if (found == nullptr || found->kind != RouteKind::Logistic ||
        find_headquarters(registry_, owner_of(registry_, route.from)) == 0) {
        return;
    }
    const auto* storage = registry_.get<Position>(route.from);
    if (storage == nullptr) {
        return;
    }
    core::EntityId nearest = 0;
    float best = 0.0f;
    registry_.each<Vehicle, Position>([&](core::EntityId id, Vehicle& vehicle, Position& position) {
        if (!vehicle.passengers.empty() || registry_.has<RouteTruck>(id) ||
            registry_.has<Passenger>(id) || !same_faction(registry_, id, route.from) ||
            truck_cargo(registry_, id) != found->cargo) {
            return;
        }
        const float away = distance_to_building(registry_, route.from, position.point);
        if (nearest == 0 || away < best) {
            nearest = id;
            best = away;
        }
    });
    if (nearest == 0) {
        return;
    }
    registry_.add(nearest, RouteTruck{route, mode, TruckLeg::ToStorage, 0, false, next_assigned_++});
    if (!staff(nearest)) {
        registry_.remove<RouteTruck>(nearest);
    }
}

bool RouteTruckSystem::staff(core::EntityId truck) {
    RouteTruck* assignment = registry_.get<RouteTruck>(truck);
    const auto* at = registry_.get<Position>(truck);
    if (assignment == nullptr || at == nullptr) {
        return false;
    }
    core::EntityId nearest = 0;
    float best = 0.0f;
    registry_.each<Worker, Position>([&](core::EntityId id, Worker& worker, Position& position) {
        if (worker.state != WorkerState::Idle || registry_.has<Passenger>(id) ||
            !same_faction(registry_, id, truck)) {
            return;
        }
        const float away = distance(position.point, at->point);
        if (nearest == 0 || away < best) {
            nearest = id;
            best = away;
        }
    });
    if (nearest == 0) {
        return false;
    }
    Worker& worker = *registry_.get<Worker>(nearest);
    worker.state = WorkerState::Working;
    worker.workplace = 0;
    registry_.remove<RouteFollower>(nearest);
    registry_.remove<PathFollower>(nearest);
    registry_.add(nearest, TruckDriver{truck, assignment->route.from});
    assignment->driver = nearest;
    bus_.publish(UnitsBoardRequested{{nearest}, truck});
    return true;
}

void RouteTruckSystem::release(RouteKey route) {
    core::EntityId latest = 0;
    std::uint64_t latest_assigned = 0;
    registry_.each<RouteTruck>([&](core::EntityId id, RouteTruck& truck) {
        if (truck.route == route && (latest == 0 || truck.assigned > latest_assigned)) {
            latest = id;
            latest_assigned = truck.assigned;
        }
    });
    if (latest != 0) {
        unassign(latest);
    }
}

void RouteTruckSystem::free_driver(core::EntityId driver, core::EntityId storage) {
    if (registry_.has<Passenger>(driver)) {
        bus_.publish(VehicleExitRequested{driver});
    }
    registry_.remove<BoardOrder>(driver);
    // Still walking to the truck: stop, or that walk fights the one home.
    registry_.remove<PathFollower>(driver);
    registry_.remove<TruckDriver>(driver);
    send_worker_home(registry_, driver, storage);
}

void RouteTruckSystem::unassign(core::EntityId truck) {
    const RouteTruck assignment = *registry_.get<RouteTruck>(truck);
    registry_.remove<RouteTruck>(truck);
    registry_.remove<PathFollower>(truck);
    if (assignment.driver == 0) {
        return;
    }
    if (registry_.has<TruckDriver>(assignment.driver)) {
        free_driver(assignment.driver, assignment.route.from);
        return;
    }
    // A driver killed while seated is still on the seat list.
    if (Vehicle* vehicle = registry_.get<Vehicle>(truck)) {
        std::erase(vehicle->passengers, assignment.driver);
    }
}

void RouteTruckSystem::resolve_loaded() {
    std::vector<core::EntityId> loaded;
    registry_.each<PendingTruckLinks>([&](core::EntityId id, PendingTruckLinks&) { loaded.push_back(id); });
    for (const core::EntityId id : loaded) {
        const PendingTruckLinks links = *registry_.get<PendingTruckLinks>(id);
        registry_.remove<PendingTruckLinks>(id);
        const RouteKey route{building_at(registry_, links.from), building_at(registry_, links.to)};
        const Route* found = network_.find(route);
        if (found == nullptr || found->kind != RouteKind::Logistic ||
            truck_cargo(registry_, id) != found->cargo) {
            continue;
        }
        registry_.add(id, RouteTruck{route, links.mode, links.leg, 0, false, next_assigned_++, links.busy});
    }
}

const Recipe* RouteTruckSystem::recipe_of(core::EntityId building) const {
    const auto* producer = registry_.get<Producer>(building);
    return producer == nullptr ? nullptr : &producer->recipe;
}

int RouteTruckSystem::transfer(core::EntityId truck, const RouteTruck& assignment,
                                const Route& route) {
    const bool at_storage = assignment.leg == TruckLeg::ToStorage;
    const core::EntityId here = at_storage ? assignment.route.from : assignment.route.to;
    const core::EntityId there = at_storage ? assignment.route.to : assignment.route.from;
    // The ends receive and send like the haulers' do: the storage takes what the mode takes,
    // the other end takes what the mode puts.
    const bool receives = at_storage ? takes(assignment.mode) : puts(assignment.mode);
    const bool sends = at_storage ? puts(assignment.mode) : takes(assignment.mode);
    if (route.cargo == RouteCargo::Liquid) {
        auto* carried = registry_.get<LiquidInventory>(truck);
        auto* from_here = registry_.get<LiquidInventory>(here);
        const auto* to_there = registry_.get<LiquidInventory>(there);
        if (carried == nullptr || from_here == nullptr || to_there == nullptr) {
            return 0;
        }
        return moved_units(
            *carried, receives, sends, [&] { unload_liquid(*carried, *from_here); },
            [&] { load_liquid(*carried, *from_here, *to_there, recipe_of(here), recipe_of(there)); });
    }
    auto* carried = registry_.get<SolidInventory>(truck);
    auto* from_here = registry_.get<SolidInventory>(here);
    const auto* to_there = registry_.get<SolidInventory>(there);
    if (carried == nullptr || from_here == nullptr || to_there == nullptr) {
        return 0;
    }
    return moved_units(
        *carried, receives, sends, [&] { unload(*carried, *from_here); },
        [&] { load_all(*carried, *from_here, *to_there); });
}

void RouteTruckSystem::tick(core::EntityId truck, float delta_time) {
    RouteTruck& assignment = *registry_.get<RouteTruck>(truck);
    const Route* route = network_.find(assignment.route);
    if (route == nullptr || route->kind != RouteKind::Logistic ||
        !registry_.has<Building>(assignment.route.from) ||
        !registry_.has<Building>(assignment.route.to)) {
        unassign(truck);
        return;
    }
    if (assignment.driver == 0) {
        // No idle worker last time: wait before scanning the workers again.
        assignment.retry = std::max(0.0f, assignment.retry - delta_time);
        if (assignment.retry > 0.0f) {
            return;
        }
        if (!staff(truck)) {
            assignment.retry = TruckPathRetrySeconds;
        }
        return;
    }
    const auto* seat = registry_.get<Passenger>(assignment.driver);
    const bool seated = seat != nullptr && seat->vehicle == truck;
    if (!registry_.has<Worker>(assignment.driver) || (assignment.boarded && !seated)) {
        // Killed, or got out: the truck is no longer manned.
        unassign(truck);
        return;
    }
    if (!seated) {
        // The boarding failed (seats taken) or was dropped: hire someone else.
        if (!assignment.boarded && !registry_.has<BoardOrder>(assignment.driver)) {
            free_driver(assignment.driver, assignment.route.from);
            assignment.driver = 0;
        }
        return;
    }
    assignment.boarded = true;
    assignment.retry = std::max(0.0f, assignment.retry - delta_time);
    const auto* position = registry_.get<Position>(truck);
    if (position == nullptr || registry_.has<ResupplyOrder>(truck) ||
        registry_.has<PathFollower>(truck) || !route->reachable()) {
        return;
    }
    const core::EntityId end =
        assignment.leg == TruckLeg::ToStorage ? assignment.route.from : assignment.route.to;
    const bool waiting = assignment.busy > 0.0f;
    if (waiting || distance_to_building(registry_, end, position->point) <= TruckReach) {
        if (waiting) {
            assignment.busy -= delta_time;
        } else {
            assignment.busy =
                static_cast<float>(transfer(truck, assignment, *route)) * TruckTransferSecondsPerUnit;
        }
        if (assignment.busy > 0.0f) {
            return;
        }
        assignment.busy = 0.0f;
        assignment.leg = assignment.leg == TruckLeg::ToStorage ? TruckLeg::ToDestination
                                                              : TruckLeg::ToStorage;
        if (lacks_fuel(registry_, truck)) {
            if (const core::EntityId supply = nearest_supply_for(registry_, truck)) {
                bus_.publish(UnitsResupplyRequested{{truck}, supply});
                return;
            }
        }
    }
    const core::EntityId next =
        assignment.leg == TruckLeg::ToStorage ? assignment.route.from : assignment.route.to;
    // Still no path since the last request (an unreachable stop): wait before searching again.
    if (assignment.retry > 0.0f) {
        return;
    }
    bus_.publish(UnitsApproachRequested{{truck}, registry_.get<Building>(next)->tile});
    assignment.retry = TruckPathRetrySeconds;
}

void RouteTruckSystem::update(float delta_time) {
    resolve_loaded();
    std::vector<core::EntityId> drivers;
    registry_.each<TruckDriver>([&](core::EntityId id, TruckDriver&) { drivers.push_back(id); });
    for (const core::EntityId id : drivers) {
        const TruckDriver driver = *registry_.get<TruckDriver>(id);
        const RouteTruck* truck = registry_.get<RouteTruck>(driver.truck);
        if (truck == nullptr || truck->driver != id) {
            free_driver(id, driver.storage);
        }
    }
    std::vector<core::EntityId> trucks;
    registry_.each<RouteTruck>([&](core::EntityId id, RouteTruck&) { trucks.push_back(id); });
    for (const core::EntityId id : trucks) {
        tick(id, delta_time);
    }
}

} // namespace world
