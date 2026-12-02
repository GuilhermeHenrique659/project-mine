#pragma once

#include "core/entity.hpp"
#include "core/registry.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/route_follower.hpp"
#include "scene/world/core/components/solid_inventory.hpp"

namespace world {

// The item rules the haulers (workers on foot, HaulSystem) and the route trucks
// (RouteTruckSystem) share when they move goods between a logistic route's two ends.

// Signs `id` up to the route follower `follower` (replacing the one it has).
void follow(core::Registry& registry, core::EntityId id, RouteFollower follower);

// Whether `destination` wants the item: a building with input sections wants only its
// inputs, and only while they have room; one without (a storage, a mine) takes anything.
bool wants(const SolidInventory& destination, Item item);

// Fills the carrier's empty inventory with the first item in a general slot of `source`
// (filtered slots hold a building's inputs and stay) that `destination` wants, as much
// as fits.
void load(SolidInventory& carrier, SolidInventory& source, const SolidInventory& destination);

// Like load(), but takes every such item (of every general slot) while the carrier has
// room, empty or not: a truck's full load.
void load_all(SolidInventory& carrier, SolidInventory& source, const SolidInventory& destination);

// Moves everything the carrier holds into `destination`, as much as fits.
void unload(SolidInventory& carrier, SolidInventory& destination);

// Liquid counterparts: load_liquid() moves one liquid held in a general (unfiltered) tank of
// `source` that `destination` accepts, as much as fits (a carrier holds one liquid at a time);
// unload_liquid() moves every liquid the carrier holds into `destination`, as much as fits.
void load_liquid(LiquidInventory& carrier, LiquidInventory& source,
                 const LiquidInventory& destination);
void unload_liquid(LiquidInventory& carrier, LiquidInventory& destination);

// Takes the worker off its logistic job: idle, walking back to its faction's headquarters
// along the headquarters -> `storage` route (it stands still when there is none).
void send_worker_home(core::Registry& registry, core::EntityId worker, core::EntityId storage);

} // namespace world
