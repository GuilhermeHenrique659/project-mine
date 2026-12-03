#pragma once

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// 4X phase 1, explore: finding out what lies beyond the base. Nothing yet: the AI sees the
// whole map until fog of war exists.
void explore(AiWorld& world, FactionId faction);

} // namespace world
