#pragma once

#include <cstddef>
#include <map>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// What one faction's AI remembers between decisions. None of it is saved: after a load the AI
// simply finds it out again.
struct AiMemory {
    // When it may look again for a site for a build-order step (by index).
    std::map<std::size_t, float> retry_at;
    // Sites it found its workers cannot walk to.
    std::vector<TileCoord> cut_off;
    // The enemy building whose territory last refused it the ore it wanted for a mine: the
    // attack goes for it first. 0 for none.
    core::EntityId blocker = 0;
};

} // namespace world
