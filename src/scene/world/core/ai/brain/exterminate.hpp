#pragma once

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/ai_memory.hpp"
#include "scene/world/core/ai/brain/priorities.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// 4X phase 4, exterminate: war on the other factions.
//
// With priorities.attack_army armed soldiers (Weapon and Ammo, ai_military.hpp) sends all but the
// priorities.home_guard of them (UnitsAttackRequested; the ShootSystem walks an ordered attacker up to its
// target) against the nearest finished enemy building holding territory, the one that refused
// its mine's ore first (AiMemory::blocker) preferred, again after each target falls; without a
// target or army, soldiers far from home walk back to `home` (UnitsMoveRequested). Soldiers
// already on the target are not ordered again.
void exterminate(AiWorld& world, AiMemory& memory, const AiPriorities& priorities, FactionId faction,
                 TileCoord home);

} // namespace world
