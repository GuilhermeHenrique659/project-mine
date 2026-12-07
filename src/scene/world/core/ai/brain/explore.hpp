#pragma once

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/ai_memory.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// 4X phase 1, explore: finding the enemy through the fog of war. While the faction knows no
// building to attack (AiWorld::attack_target) and has an armed soldier, its last armed soldier
// is the scout (AiMemory::scout): it walks (Move) to the unexplored tile nearest `home`, and
// to the next once that one is explored. A goal still unexplored after AiScoutTimeout is
// given up (out of reach). Once a target is known the scout is released.
void explore(AiWorld& world, AiMemory& memory, FactionId faction, TileCoord home, float clock);

} // namespace world
