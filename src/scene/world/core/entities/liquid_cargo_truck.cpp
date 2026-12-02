#include "scene/world/core/entities/liquid_cargo_truck.hpp"

#include <memory>

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

core::EntityId spawn_liquid_cargo_truck(core::Registry& registry, std::string label,
                                        WorldPoint position) {
    const core::EntityId id =
        spawn_vehicle(registry, std::move(label), position,
                      {LiquidCargoTruckSeats, LiquidCargoTruckSpeed, LiquidCargoTruckHealth, 0,
                       LiquidCargoTruckArchetype, LiquidCargoTruckFuelCapacity, LiquidCargoTruckFuelPerTile, LiquidCargoTruckBodyRadius});
    registry.add(id, LiquidInventory{LiquidCargoTruckCapacity});
    registry.add(id, Drive{std::make_unique<WheeledDrive>(LiquidCargoTruckDrive)});
    return id;
}

} // namespace world
