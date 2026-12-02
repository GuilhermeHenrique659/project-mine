#include "scene/world/core/ai/site_choice.hpp"

#include <cmath>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

// Whether another faction (not nobody) has a building within AiContestRadius of `site`.
bool contested(const core::Registry& registry, FactionId faction, TileCoord site) {
    for (const core::Entity& entity : registry.entities()) {
        const Building* building = registry.get<Building>(entity.id);
        const FactionId owner = owner_of(registry, entity.id);
        if (building == nullptr || owner == faction || owner == NoFaction) {
            continue;
        }
        const float gap = std::hypot(static_cast<float>(building->tile.x - site.x),
                                     static_cast<float>(building->tile.y - site.y));
        if (gap <= static_cast<float>(AiContestRadius)) {
            return true;
        }
    }
    return false;
}

} // namespace

float site_score(const SiteContext& context, TileCoord site, const AiPersonality& personality) {
    const float distance = std::hypot(static_cast<float>(site.x - context.home.x),
                                      static_cast<float>(site.y - context.home.y));
    const float danger = context.threats.danger_for(context.faction, site, AiDangerRadius);
    float score = 1.0f / (1.0f + distance / personality.distance_scale) /
                  (1.0f + personality.danger_aversion * danger);
    if (contested(context.registry, context.faction, site)) {
        score *= personality.contest_penalty;
    }
    return score;
}

} // namespace world
