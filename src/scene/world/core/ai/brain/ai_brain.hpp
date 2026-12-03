#pragma once

#include <map>
#include <vector>

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/ai_memory.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/ai/site_choice.hpp"

namespace world {

// The decisions of the AIs: what a faction does in one think, in the four phases of a 4X game
// (explore, expand, exploit, exterminate; one file each), seeing and changing the world only
// through an AiWorld (so it is tested against a fake) and remembering per faction in an
// AiMemory. Each decision, in order: the haulers' minimum, staffing, extra haulers and
// rebalancing (exploit), the next build step (expand), recruiting (exploit), the attack
// (exterminate). A faction without a finished headquarters does nothing.
// The AiWorld must outlive it.
class AiBrain {
public:
    AiBrain(AiWorld& world, std::vector<AiBuildStep> order, AiPersonality personality = {});

    // One decision of `faction`; `clock` is the seconds played.
    void think(FactionId faction, float clock);

private:
    AiWorld& world_;
    std::vector<AiBuildStep> order_;
    AiPersonality personality_;
    std::map<FactionId, AiMemory> memory_;
};

} // namespace world
