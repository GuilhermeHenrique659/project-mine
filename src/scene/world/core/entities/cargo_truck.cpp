#include "scene/world/core/entities/cargo_truck.hpp"

#include <memory>

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

core::EntityId spawn_cargo_truck(core::Registry& registry, std::string label, WorldPoint position) {
    const core::EntityId id =
        spawn_vehicle(registry, std::move(label), position,
                      {CargoTruckSeats, CargoTruckSpeed, CargoTruckHealth, CargoTruckInventorySlots,
                       CargoTruckArchetype, CargoTruckFuelCapacity, CargoTruckFuelPerTile, CargoTruckBodyRadius});
    registry.add(id, Drive{std::make_unique<WheeledDrive>(CargoTruckDrive)});
    return id;
}

} // namespace world
