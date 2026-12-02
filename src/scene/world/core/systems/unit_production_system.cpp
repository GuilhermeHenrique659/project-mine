#include "scene/world/core/systems/unit_production_system.hpp"

#include "scene/world/core/components/position.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/spawn.hpp"

namespace world {

IdleReason UnitProductionSystem::craft(core::EntityId id, const Building& building,
                                       Inventory& inventory, const Recipe& recipe) {
    if (!has_inputs(inventory, recipe)) {
        return IdleReason::MissingInput;
    }
    const auto made = factory_.spawn(registry_, recipe.spawns->archetype, recipe.spawns->label);
    if (!made) {
        return IdleReason::OutputFull;
    }
    // Rolled out beside the building, like a recruit, its whole body clear of it (a
    // vehicle's hull reaches past its tile); nowhere free = it waits.
    const auto tile =
        spawn_tile(registry_, terrain_, building, body_radius_of(registry_, *made, 0.0f));
    if (!tile) {
        registry_.destroy(*made);
        return IdleReason::OutputFull;
    }
    if (Position* position = registry_.get<Position>(*made)) {
        position->point = centre_of(*tile);
    }
    inherit_owner(registry_, *made, id);
    for (const ItemStack& input : recipe.inputs) {
        inventory.remove(input.item, input.count);
    }
    return IdleReason::None;
}

} // namespace world
