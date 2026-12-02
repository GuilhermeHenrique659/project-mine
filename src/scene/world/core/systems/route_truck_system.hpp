#pragma once

#include <cstdint>
#include <optional>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/route_truck.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// How close (tiles from the building's footprint edge) a route truck must stop to transfer
// goods: it arrives within VehicleArriveReach of a tile beside the building and may coast.
inline constexpr float TruckReach = 2.0f;

// What a vehicle can haul on a logistic route: Liquid with a liquid tank, Solid with solid
// slots and no weapon (a tank's Ammo is not cargo); nullopt for anything else. The fuel tank
// is not cargo.
std::optional<RouteCargo> truck_cargo(const core::Registry& registry, core::EntityId vehicle);

// Trucks on the logistic routes (see RouteTruck):
// - on TruckHaulersRequested +1 it picks the free truck (same faction, empty, not on a route,
//   truck_cargo() = the route's cargo) nearest to the route's storage and the nearest idle
//   worker of the faction, and the worker gets a BoardOrder for it (VehicleSystem); nothing
//   happens without either, without a headquarters, or on a route that is not Logistic.
//   With -1 the route's most recently assigned truck is released: the driver gets out, goes
//   idle and walks home, the truck stays parked with its cargo.
// - on HaulModeRequested it switches every truck of the route to the mode;
// - each update, a truck whose driver sits inside and that has neither a ResupplyOrder nor a
//   path is at the end of a leg: if within TruckReach of that end's building it transfers
//   at once and then waits RouteTruck::busy = units moved * TruckTransferSecondsPerUnit
//   (no wait when nothing moved), and only then (the ends receive and send like the haulers' do, see HaulSystem: solid = the whole
//   inventory, with hauling.hpp's rules; liquid = one liquid at a time, from the unfiltered
//   tanks), switches ends and, when low on fuel and a supply has Fuel, goes resupplying
//   (UnitsResupplyRequested, which pauses its route until done); otherwise it drives to the
//   (new) end (UnitsApproachRequested). A route gone releases the truck; a driver gone
//   (killed, got out) takes the truck off the route; a truck gone sends its driver home.
// - a loaded truck (PendingTruckLinks) gets its RouteTruck back with no driver; a truck
//   without a driver asks for the nearest idle worker like a new assignment.
// Runs after VehicleSystem. Everything passed must outlive it.
class RouteTruckSystem : public System {
public:
    RouteTruckSystem(core::Registry& registry, event::EventBus& bus, const RouteNetwork& network);

    void update(float delta_time) override;

private:
    void assign(RouteKey route, HaulMode mode);
    void release(RouteKey route);
    void resolve_loaded();
    // Gives the truck the nearest idle worker as driver (a BoardOrder); false when none.
    bool staff(core::EntityId truck);
    // Takes the truck off its route and frees its driver (if any).
    void unassign(core::EntityId truck);
    // Frees the worker from driving: out of the truck, idle, walking home.
    void free_driver(core::EntityId driver, core::EntityId storage);
    void tick(core::EntityId truck, float delta_time);
    // The recipe a route end makes, or null (a storage).
    const Recipe* recipe_of(core::EntityId building) const;
    // Moves the goods at once; returns the units moved (unloaded and loaded).
    int transfer(core::EntityId truck, const RouteTruck& assignment, const Route& route);

    core::Registry& registry_;
    event::EventBus& bus_;
    const RouteNetwork& network_;
    std::uint64_t next_assigned_ = 1;
    event::ScopedSubscription trucks_subscription_;
    event::ScopedSubscription mode_subscription_;
};

} // namespace world
