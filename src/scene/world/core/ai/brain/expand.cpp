#include "scene/world/core/ai/brain/expand.hpp"

#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/brain/needs.hpp"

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

// The build planner: the highest-scoring need the faction can pay for and place. An
// unaffordable need is saved up for (nothing lower goes ahead); one with no site is retried
// after AiSiteRetryInterval and the next need goes ahead meanwhile.
void plan(AiWorld& world, AiMemory& memory, const AiPersonality& personality, const AiPriorities& priorities,
          const AiPersonality& site_personality, FactionId faction, float clock) {
    for (const AiNeedScore& need : ai_needs(world, faction, personality, priorities)) {
        if (!world.is_buildable(need.type)) {
            continue;
        }
        const auto key = std::make_pair(need.type, need.ore);
        const auto retry = memory.need_retry_at.find(key);
        if (retry != memory.need_retry_at.end() && clock < retry->second) {
            continue;
        }
        // What to build for it: the need itself, or when it cannot be paid for the producer of
        // the good it lacks, down the chain.
        AiBuildStep step{need.type, need.ore};
        // A generator waiting for its fuel will cover the power once fed; another would starve
        // too. With its fuel low the fuel's mine comes instead, else it is only waiting for a hauler.
        if (need.need == AiNeed::Power && world.generator_starving(faction)) {
            if (world.stock_of(faction, items::Coal) >= AiLowStock) {
                return;
            }
            step = *ai_producer_of(items::Coal);
        }
        core::EntityId payer = world.payer_for(faction, step.type);
        for (int depth = 0; payer == 0; ++depth) {
            const std::optional<Item> lacking = depth < AiProducerDepth ? world.lacking_cost(faction, step.type) : std::nullopt;
            if (!lacking) {
                // Held in total (or no way to trace it): gather it into the commander, else save up.
                payer = world.gather_cost(faction, step.type);
                if (payer != 0) {
                    break;
                }
            }
            const std::optional<AiBuildStep> producer = lacking ? ai_producer_of(*lacking) : std::nullopt;
            if (!producer || !world.is_buildable(producer->type)) {
                // Saving up for it: a lower need never jumps ahead.
                return;
            }
            step = *producer;
            // A producer the faction could not power would only starve: saving up.
            if (world.power_short(faction, step.type, 0.0f)) {
                return;
            }
            const auto producer_retry = memory.need_retry_at.find({step.type, step.ore});
            if (producer_retry != memory.need_retry_at.end() && clock < producer_retry->second) {
                return;
            }
            payer = world.payer_for(faction, step.type);
        }
        const auto site = best_site(world, memory, site_personality, faction, step);
        if (step.ore) {
            note_blocker(world, memory, faction, *step.ore);
        }
        if (!site) {
            // Retried later; meanwhile the next need goes ahead, whether this was the need or
            // the producer it was traced to (else a coal mine with no site stalls the planner).
            memory.need_retry_at[{step.type, step.ore}] = clock + AiSiteRetryInterval;
            continue;
        }
        world.send(Build{step.type, *site, payer});
        return;
    }
}

} // namespace

void expand(AiWorld& world, AiMemory& memory, const std::vector<AiBuildStep>& opening,
            const AiPersonality& personality, const AiPriorities& priorities,
            const AiPersonality& site_personality, FactionId faction, float clock) {
    if (world.has_construction_site(faction)) {
        return;
    }
    const float power_margin = priorities.power_margin;
    const auto& order = opening;
    bool opening_pending = false;
    for (std::size_t index = 0; index < order.size(); ++index) {
        const AiBuildStep& step = order[index];
        int wanted = 0;
        for (std::size_t before = 0; before <= index; ++before) {
            wanted += same_step(order[before], step) ? 1 : 0;
        }
        if (world.built_count(faction, step.type, step.ore) >= wanted) {
            continue;
        }
        opening_pending = true;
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
            opening_pending = chosen.type != step.type || world.is_buildable(step.type);
            continue;
        }
        const core::EntityId payer = world.payer_for(faction, chosen.type);
        if (payer == 0) {
            // Saving up for it: later steps wait their turn.
            return;
        }
        const auto site = best_site(world, memory, site_personality, faction, chosen);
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
    if (opening_pending) {
        return;
    }
    plan(world, memory, personality, priorities, site_personality, faction, clock);
}

} // namespace world
