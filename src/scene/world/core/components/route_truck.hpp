#pragma once

#include <cstdint>

#include "core/entity.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"

namespace world {

// Which end of its route a route truck is heading to (or has just served).
enum class TruckLeg { ToStorage, ToDestination };

// Also the save-file key of the leg.
constexpr const char* to_string(TruckLeg leg) {
    return leg == TruckLeg::ToDestination ? "ToDestination" : "ToStorage";
}

// Seconds a truck spends loading or unloading at a route end, per unit moved (an item for solid
// cargo, a liquid unit for liquid), the unloaded and loaded units of a stop counted together.
constexpr float TruckTransferSecondsPerUnit = 0.01f;
// How long a truck whose request for a path produced none waits before asking again, so an
// unreachable stop costs one path search per wait instead of one per tick.
constexpr float TruckPathRetrySeconds = 1.0f;

// A vehicle assigned (by the player, TruckHaulersRequested) to a logistic route: a worker
// (`driver`) boards it and it drives storage -> other end -> storage forever, transferring
// goods at each end in `mode` (see RouteTruckSystem). `boarded` turns true once the driver
// sits inside; `driver` 0 = no driver yet (a loaded truck asks for one). `assigned` orders
// the route's trucks (the highest is released first). `busy` is the seconds the truck still
// waits at its stop for the goods it moved (the leg flips and it departs when it reaches 0). Saved by the RouteTruckCodec
// (see PendingTruckLinks).
struct RouteTruck {
    RouteKey route;
    HaulMode mode = HaulMode::Take;
    TruckLeg leg = TruckLeg::ToStorage;
    core::EntityId driver = 0;
    bool boarded = false;
    std::uint64_t assigned = 0;
    float busy = 0.0f;
    // Seconds before it may ask for a path again (TruckPathRetrySeconds); not saved.
    float retry = 0.0f;
};

// On the worker driving a RouteTruck: its truck and its route's storage (where it walks
// home from when released). Not saved (a loaded truck asks again).
struct TruckDriver {
    core::EntityId truck = 0;
    core::EntityId storage = 0;
};

// A loaded route truck's route by building tiles (ids are not saved), its mode and leg. The
// RouteTruckSystem turns it into a RouteTruck on its next update (a building no longer
// there = the truck is just parked) and removes it.
struct PendingTruckLinks {
    TileCoord from{};
    TileCoord to{};
    HaulMode mode = HaulMode::Take;
    TruckLeg leg = TruckLeg::ToStorage;
    float busy = 0.0f;
};

} // namespace world
