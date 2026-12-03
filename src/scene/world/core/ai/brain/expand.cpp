#include "scene/world/core/ai/brain/expand.hpp"

#include "scene/world/core/ai/ai_tuning.hpp"

namespace world {

namespace {

bool same_step(const AiBuildStep& a, const AiBuildStep& b) {
    return a.type == b.type && a.ore == b.ore;
}

// The best-scoring (site_score) of the candidate sites for `step` that its workers can
// walk to; the ones they cannot are remembered as cut off.
std::optional<TileCoord> best_site(AiWorld& world, AiMemory& memory, const AiPersonality& personality,
                                   FactionId faction, const AiBuildStep& step) {
    std::vector<TileCoord>& cut_off = memory.cut_off;
    const std::vector<TileCoord> sites = world.candidate_sites(faction, step.type, step.ore, cut_off, personality);
    int tried = 0;
    for (const TileCoord site : sites) {
        if (tried++ >= AiSiteAttempts) {
            break;
        }
        if (world.can_walk_from_home(faction, site)) {
            return site;
        }
        cut_off.push_back(site);
    }
    return std::nullopt;
}

// Remembers the enemy building whose territory holds the centre of the nearest node of the step's ore, if one does.
void note_blocker(AiWorld& world, AiMemory& memory, FactionId faction, TileType ore) {
    if (const core::EntityId blocker = world.ore_blocker(faction, ore)) {
        memory.blocker = blocker;
    }
}

} // namespace

void expand(AiWorld& world, AiMemory& memory, const std::vector<AiBuildStep>& order,
            const AiPersonality& personality, float power_margin, FactionId faction, float clock) {
    if (world.has_construction_site(faction)) {
        return;
    }
    for (std::size_t index = 0; index < order.size(); ++index) {
        const AiBuildStep& step = order[index];
        int wanted = 0;
        for (std::size_t before = 0; before <= index; ++before) {
            wanted += same_step(order[before], step) ? 1 : 0;
        }
        if (world.built_count(faction, step.type, step.ore) >= wanted) {
            continue;
        }
        const auto retry = memory.retry_at.find(index);
        if (retry != memory.retry_at.end() && clock < retry->second) {
            // Looked for in vain not long ago: the next step meanwhile, once something earns.
            if (!world.has_producer(faction)) {
                return;
            }
            continue;
        }
        // Power and hands first: a building the faction could not feed or staff waits behind a
        // coal generator or a house.
        AiBuildStep chosen = step;
        if (world.power_short(faction, step.type, power_margin)) {
            // A generator waiting for its fuel will cover it soon; another would starve too.
            if (world.generator_starving(faction)) {
                return;
            }
            const bool generator_affordable = world.payer_for(faction, BuildingType::CoalGenerator) != 0;
            if (!generator_affordable && world.power_short(faction, step.type, 0.0f)) {
                // Neither a generator nor the power for it: saving up.
                return;
            }
            // Without the means for a generator (its steel comes from the steelworks) a
            // building that still fits the supply goes ahead, eating into the margin.
            if (generator_affordable) {
                chosen = {BuildingType::CoalGenerator, std::nullopt};
            }
        } else if (world.workers_short(faction, step.type) && world.payer_for(faction, BuildingType::House) != 0) {
            // Without the means for a house the step goes ahead understaffed: it still works,
            // slower, and may be what pays for houses (a steelworks).
            chosen = {BuildingType::House, std::nullopt};
        }
        if (!world.is_buildable(chosen.type)) {
            continue;
        }
        const core::EntityId payer = world.payer_for(faction, chosen.type);
        if (payer == 0) {
            // Saving up for it: later steps wait their turn.
            return;
        }
        const auto site = best_site(world, memory, personality, faction, chosen);
        if (chosen.ore) {
            note_blocker(world, memory, faction, *chosen.ore);
        }
        if (!site) {
            // Nowhere to put it (no such ore nearby): this one later. The next step meanwhile,
            // once something earns: before that, skipping ahead would spend the first mine's ore.
            memory.retry_at[index] = clock + AiSiteRetryInterval;
            if (!world.has_producer(faction)) {
                return;
            }
            continue;
        }
        world.send(Build{chosen.type, *site, payer});
        return;
    }
}

} // namespace world
