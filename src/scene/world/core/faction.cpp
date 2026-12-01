#include "scene/world/core/faction.hpp"

#include "scene/world/core/components/building.hpp"

namespace world {

FactionId owner_of(const core::Registry& registry, core::EntityId id) {
    const Owner* owner = registry.get<Owner>(id);
    return owner == nullptr ? NoFaction : owner->faction;
}

bool same_faction(const core::Registry& registry, core::EntityId a, core::EntityId b) {
    return owner_of(registry, a) == owner_of(registry, b);
}

bool are_enemies(const core::Registry& registry, core::EntityId a, core::EntityId b) {
    const FactionId first = owner_of(registry, a);
    const FactionId second = owner_of(registry, b);
    return first != NoFaction && second != NoFaction && first != second;
}

core::EntityId find_headquarters(const core::Registry& registry, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        const auto* building = registry.get<Building>(entity.id);
        if (building != nullptr && building->type == BuildingType::Headquarters &&
            !registry.has<ConstructionSite>(entity.id) && owner_of(registry, entity.id) == faction) {
            return entity.id;
        }
    }
    return 0;
}

void set_owner(core::Registry& registry, core::EntityId id, FactionId faction) {
    if (faction == NoFaction) {
        registry.remove<Owner>(id);
        return;
    }
    registry.add(id, Owner{faction});
}

void inherit_owner(core::Registry& registry, core::EntityId entity, core::EntityId source) {
    set_owner(registry, entity, owner_of(registry, source));
}

} // namespace world
