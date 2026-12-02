#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// How close (tiles from the footprint edge) a soldier must be to take from a supply.
inline constexpr float SupplyReach = 1.0f;

// Seconds between two automatic searches for soldiers lacking a weapon or ammo.
inline constexpr float AutoResupplyInterval = 5.0f;

// A unit-crewed vehicle (takes_orders) goes for fuel below this fraction of its tank.
inline constexpr float LowFuelFraction = 0.25f;

// Whether the vehicle's Diesel is below LowFuelFraction of its tank (false without a tank).
bool lacks_fuel(const core::Registry& registry, core::EntityId vehicle);

// Whether the vehicle has a weapon that fires Ammo and none in its inventory.
bool lacks_ammo(const core::Registry& registry, core::EntityId vehicle);

// The nearest finished Supply of the vehicle's faction holding what it lacks: Diesel when
// lacks_fuel(), Ammo when lacks_ammo(); 0 = none (or nothing lacking).
core::EntityId nearest_supply_for(const core::Registry& registry, core::EntityId vehicle);

// The nearest finished Supply of the vehicle's faction within SupplyReach of it; 0 = none.
core::EntityId supply_in_reach(const core::Registry& registry, core::EntityId vehicle);

// Whether the player's own vehicle (it carries the player) has a supply within reach: the
// vehicle panel shows its Resupply button then.
bool can_resupply_vehicle(const core::Registry& registry, core::EntityId vehicle);

// Fills the vehicle's fuel tank with the Diesel `supply` holds and tops its inventory's Ammo
// up to one full stack from the supply's Ammo.
void resupply_vehicle(core::Registry& registry, core::EntityId vehicle, core::EntityId supply);

// Resupplying soldiers and vehicles at a Supply building (the Barracks, the Storage Outpost).
// On UnitsResupplyRequested, each soldier gets a ResupplyOrder and a path (around water and
// buildings) to a free tile next to the building; UnitsMoveRequested drops the order.
// update(): a soldier with an order that is within SupplyReach takes one Weapon (only when
// it holds none) and tops its Ammo up to one full stack, from what the supply holds, then
// drops the order; one that stopped out of reach (no path) drops it too.
// Every AutoResupplyInterval seconds, each soldier with no weapon or no ammo that is not
// walking (no PathFollower) nor already resupplying is sent the same way to the nearest
// finished supply holding something it lacks. Everything passed must outlive it.
// Vehicles crewed by units (not the player) take the same orders and trips, with
// resupply_vehicle() on arrival: they go when below LowFuelFraction of fuel or out of Ammo
// (the Diesel or Ammo a supply holds). VehicleResupplyRequested (the player's own vehicle)
// resupplies at once when can_resupply_vehicle(), with no trip.
class ResupplySystem : public System {
public:
    ResupplySystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain);

    void update(float delta_time) override;

private:
    void order(const UnitsResupplyRequested& request);
    void resupply_player_vehicle(const VehicleResupplyRequested& request);
    // Gives the soldier a ResupplyOrder and, when out of reach, a path beside `supply`.
    void send(core::EntityId soldier, core::EntityId supply);
    // Sends every idle soldier lacking a weapon or ammo to its nearest_supply(), and every
    // idle unit-crewed vehicle to its nearest_supply_for().
    void seek_supplies();
    // The nearest finished Supply holding something `carried` lacks; 0 = none.
    // The nearest finished supply of the soldier's faction holding something it lacks.
    core::EntityId nearest_supply(core::EntityId soldier, WorldPoint point,
                                  const SolidInventory& carried) const;
    bool is_blocked(TileCoord tile) const;

    core::Registry& registry_;
    const Terrain& terrain_;
    event::ScopedSubscription subscription_;
    event::ScopedSubscription move_subscription_;
    event::ScopedSubscription vehicle_subscription_;
    float since_search_ = 0.0f;
};

} // namespace world
