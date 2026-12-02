#pragma once

#include <string>
#include <vector>

#include "core/registry.hpp"

namespace scene::world {

// The detail lines of a building, one per feature it has, in this order:
// "State: Working" / "State: Idle (no power)" (BuildingStatus), "Power: 100 kW"
// (PowerConsumer; "Power: 100 kW (75% power)" in a brownout), "Generates: 1000 kW" (Generator),
// "Fuel: 180 / 300" (FuelTank, a vehicle). Empty for an entity with none.
std::vector<std::string> building_details(const core::Registry& registry, core::EntityId id);

} // namespace scene::world
