#include "scene/world/core/ai/brain/explore.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/ai/ai_tuning.hpp"

namespace world {

void explore(AiWorld& world, AiMemory& memory, FactionId faction, TileCoord home, float clock) {
    const std::vector<core::EntityId> armed = world.armed_soldiers(faction);
    if (armed.empty() || world.attack_target(faction, memory.blocker) != 0) {
        memory.scout = 0;
        memory.scout_goal.reset();
        return;
    }
    const bool scout_alive = std::find(armed.begin(), armed.end(), memory.scout) != armed.end();
    if (scout_alive && memory.scout_goal && !world.explored(faction, *memory.scout_goal)) {
        if (clock - memory.scout_sent_at < AiScoutTimeout) {
            return; // still on its way
        }
        memory.scout_skipped.push_back(*memory.scout_goal);
    }
    memory.scout_goal = world.unexplored_tile(faction, home, memory.scout_skipped);
    if (!memory.scout_goal) {
        memory.scout = 0; // nothing left to explore: no scout
        return;
    }
    if (!scout_alive) {
        memory.scout = armed.back();
    }
    memory.scout_sent_at = clock;
    world.send(Move{{memory.scout}, *memory.scout_goal});
}

} // namespace world
