#include "scene/world/core/entities/character.hpp"

#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/position.hpp"

namespace world {

core::EntityId spawn_character(core::Registry& registry, std::string label, WorldPoint position) {
    const core::EntityId id = registry.create(std::move(label));
    registry.add(id, Character{});
    registry.add(id, Facing{});
    registry.add(id, Position{position});
    registry.add(id, Mover{CharacterSpeed});
    registry.add(id, SolidInventory{CharacterInventorySlots});
    registry.add(id, Builder{});
    registry.add(id, Health{});
    registry.add(id, PassiveSkills{});
    return id;
}

} // namespace world
