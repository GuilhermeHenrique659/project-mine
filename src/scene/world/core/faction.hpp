#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// The faction of the entity: its Owner, NoFaction without one (or for an unknown id).
FactionId owner_of(const core::Registry& registry, core::EntityId id);

// Whether both entities belong to the same faction (two entities of no faction count as
// one group). Every rule between two entities that only works among allies (power,
// workers, routes, supplies, boarding, transfers) checks this.
bool same_faction(const core::Registry& registry, core::EntityId a, core::EntityId b);

// Whether the two are enemies: both belong to a faction, and not the same one (what belongs
// to nobody is nobody's enemy).
bool are_enemies(const core::Registry& registry, core::EntityId a, core::EntityId b);

// Gives the entity to `faction`; NoFaction removes its Owner.
void set_owner(core::Registry& registry, core::EntityId id, FactionId faction);

// The finished headquarters of `faction` (where its workers walk from), 0 when it has none.
core::EntityId find_headquarters(const core::Registry& registry, FactionId faction);

// Gives `entity` the faction of `source` (a unit coming out of a building).
void inherit_owner(core::Registry& registry, core::EntityId entity, core::EntityId source);

} // namespace world
