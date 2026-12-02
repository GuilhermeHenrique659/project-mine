#include "scene/world/core/entities/battle_tank.hpp"

#include "scene/world/core/components/combat.hpp"
#include <memory>

#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/drive/tracked_drive.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

core::EntityId spawn_battle_tank(core::Registry& registry, std::string label, WorldPoint position) {
    const core::EntityId id =
        spawn_vehicle(registry, std::move(label), position,
                      {BattleTankSeats, BattleTankSpeed, BattleTankHealth, BattleTankInventorySlots,
                       BattleTankArchetype, BattleTankFuelCapacity, BattleTankFuelPerTile, BattleTankBodyRadius});
    registry.add(id, Drive{std::make_unique<TrackedDrive>(BattleTankDrive)});
    registry.add(id, Shooter{});
    registry.add(id, MountedWeapon{TankCannon});
    return id;
}

} // namespace world
