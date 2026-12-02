#include "scene/world/core/entities/mobile_artillery.hpp"

#include <memory>

#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/drive.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/vehicle.hpp"

namespace world {

core::EntityId spawn_mobile_artillery(core::Registry& registry, std::string label,
                                      WorldPoint position) {
    const core::EntityId id = spawn_vehicle(
        registry, std::move(label), position,
        {MobileArtillerySeats, MobileArtillerySpeed, MobileArtilleryHealth, MobileArtilleryInventorySlots,
         MobileArtilleryArchetype, MobileArtilleryFuelCapacity, MobileArtilleryFuelPerTile, MobileArtilleryBodyRadius});
    registry.add(id, Drive{std::make_unique<WheeledDrive>(MobileArtilleryDrive)});
    registry.add(id, Shooter{});
    registry.add(id, MountedWeapon{ArtilleryGun});
    return id;
}

} // namespace world
