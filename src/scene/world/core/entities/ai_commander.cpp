#include "scene/world/core/entities/ai_commander.hpp"

#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/character.hpp"

namespace world {

core::EntityId spawn_ai_commander(core::Registry& registry, std::string label) {
    const core::EntityId id = registry.create(std::move(label));
    registry.add(id, AiCommander{});
    registry.add(id, SolidInventory{CharacterInventorySlots});
    return id;
}

} // namespace world
