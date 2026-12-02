#include "scene/world/core/entities/player.hpp"

#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

core::EntityId find_player(const core::Registry& registry) {
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<PlayerControlled>(entity.id)) {
            return entity.id;
        }
    }
    return 0;
}

core::EntityId spawn_new_player(core::Registry& registry, const EntityFactory& factory,
                                FactionId faction) {
    const core::EntityId player = *factory.spawn(registry, "character", "Player");
    registry.add(player, PlayerControlled{});
    set_owner(registry, player, faction);
    SolidInventory& inventory = *registry.get<SolidInventory>(player);
    inventory.add(items::IronOre, StartingIronOre);
    inventory.add(items::Weapon, StartingWeapons);
    inventory.add(items::Ammo, StartingAmmo);
    const auto tank = factory.spawn(registry, BattleTankArchetype, "Battle Tank");
    registry.get<Position>(*tank)->point = StartingTankPosition;
    set_owner(registry, *tank, faction);
    return player;
}

} // namespace world
