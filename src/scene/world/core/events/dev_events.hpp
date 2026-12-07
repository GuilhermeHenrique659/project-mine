#pragma once

#include <string>

#include "core/entity.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

// Developer tools (the F3 panel): cheats that bypass the game's rules, applied by the
// DevSystem. They go through the bus and the tick like any request, so the simulation still
// only changes inside a tick.

// Puts `count` of `item` into the target's inventory for free (what does not fit is dropped).
struct DevItemsRequested {
    core::EntityId target = 0;
    ItemType item = ItemType::IronOre;
    int count = 0;
};

// Spawns an entity of `archetype` (an EntityFactory name), labelled `label`, of `faction` on a
// free tile beside `near`. A soldier comes armed; a `crewed` vehicle comes with an armed soldier of the same
// faction inside (and Ammo for its mounted gun), so it can drive and fight.
struct DevSpawnRequested {
    std::string archetype;
    std::string label;
    FactionId faction = NoFaction;
    core::EntityId near = 0;
    bool crewed = false;
};

// Restores the target's Health to MaxHealth.
struct DevHealRequested {
    core::EntityId target = 0;
};

// Makes the target take no damage (Invulnerable), or takes that away.
struct DevGodModeRequested {
    core::EntityId target = 0;
    bool enabled = false;
};

// Finishes at once every construction site of `faction`.
struct DevFinishConstructionRequested {
    FactionId faction = NoFaction;
};

// Sets the AI faction's aggressiveness and conservativeness (clamped to 0..1).
struct DevAiPersonalityRequested {
    FactionId faction = NoFaction;
    float aggressiveness = 0.5f;
    float conservativeness = 0.5f;
};

} // namespace world
