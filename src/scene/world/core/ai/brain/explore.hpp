#pragma once

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// 4X phase 1, explore: finding out what lies beyond the base. Nothing yet: the fog of war
// (FogOfWar) tracks what each AI faction has seen, but the AI does not read it yet.
void explore(AiWorld& world, FactionId faction);

} // namespace world
