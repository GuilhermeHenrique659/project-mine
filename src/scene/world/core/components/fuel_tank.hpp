#pragma once

#include "core/entity.hpp"
#include "core/registry.hpp"
#include "scene/world/core/components/inventory.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"

namespace world {

// A vehicle's fuel: a tank that takes only Diesel, kept apart from the vehicle's cargo (a
// liquid cargo truck has both a LiquidInventory for its load and this for its engine).
// The VehicleMoveSystem burns `per_tile` units for every tile driven; with the tank empty
// the VehicleDriveSystem gives the drive no control, so the vehicle stops. `burned` is the
// fraction of a unit already burned, so a slow vehicle still uses fuel. Only the amount is
// saved (FuelCodec): the capacity and the burn rate come from the vehicle's spec.
struct FuelTank {
    LiquidInventory tank;
    float per_tile = 0.0f;
    float burned = 0.0f;

    // A tank of `capacity` that holds only Diesel (the general tank has no room), full.
    FuelTank(int capacity, float per_tile_driven);

    int amount() const { return tank.count(items::Diesel); }
    int capacity() const { return tank.capacity(); }
    bool empty() const { return amount() == 0; }
};

// Burns `tiles` driven worth of fuel from `fuel`, whole units at a time (the fraction
// stays in `burned`). It never goes below empty.
void burn_fuel(FuelTank& fuel, float tiles);

// Moves Diesel from `from` (e.g. a Storage Outpost's tank) into the fuel tank of `vehicle`
// until the tank is full or `from` has no more Diesel. Returns the amount moved (0 for an
// entity without a fuel tank).
int refuel(core::Registry& registry, core::EntityId vehicle, Inventory& from);

} // namespace world
