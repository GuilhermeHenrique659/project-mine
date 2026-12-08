#include "scene/world/core/ai/brain/exterminate.hpp"

#include <vector>

#include "scene/world/core/ai/ai_military.hpp"

namespace world {

void exterminate(AiWorld& world, AiMemory& memory, const AiPriorities& priorities, FactionId faction,
                 TileCoord home) {
    const std::vector<core::EntityId> armed = world.armed_soldiers(faction);
    const std::vector<core::EntityId> group = attack_group(armed, priorities.attack_army, priorities.home_guard);
    const core::EntityId target = group.empty() ? 0 : world.attack_target(faction, memory.blocker);
    if (target != 0) {
        // Only those not already on it: an order given again would restart their walk.
        std::vector<core::EntityId> sent;
        for (const core::EntityId soldier : group) {
            if (world.attack_order_of(soldier) != target) {
                sent.push_back(soldier);
            }
        }
        if (!sent.empty()) {
            world.send(Attack{sent, target});
        }
        return;
    }
    // No target or no army: whoever stands far from home, idle, walks back to it.
    // The scout (explore()) is out on purpose.
    std::vector<core::EntityId> returning = world.idle_far_from_home(faction, armed);
    std::erase(returning, memory.scout);
    if (!returning.empty()) {
        world.send(Move{std::move(returning), home});
    }
}

} // namespace world
