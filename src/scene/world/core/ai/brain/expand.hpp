#pragma once

#include <vector>

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/ai_memory.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/ai/brain/priorities.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// 4X phase 2, expand: growing the base, first along the opening, then by what it lacks.
//
// While none of its buildings is under construction, asks for the first undone step of the
// opening that it can pay for (payer_for()) and place (BuildRequested). A step its generators
// could not power (a fuelled one counts only while it runs) is preceded by a Coal Generator (or
// waits, while one of its generators waits for fuel); one its workers could not staff (every
// job, haulers and the builder reserve counted) by a House when it can pay for one (else it is
// built understaffed: it still works, slower). For a mine the site is the best by site_score()
// of the free spots nearest the centres of up to AiSiteCandidates ore nodes of its ore within
// AiClaimRadius of its headquarters, for anything else the free spot nearest the headquarters
// within AiBuildRadius; always with a free walkway all round, and only where its workers can
// walk from the headquarters (an ore node they cannot reach is left out, AiUnreachableRadius
// around it; any other site only on that very tile). A step with no site is not looked for
// again before AiSiteRetryInterval, and is skipped once the faction has a finished producer
// (before that it waits, keeping its ore for the first mine).
//
// Once every opening step is done, the planner runs on each think and never ends: it walks
// ai_needs() highest first and builds the first need it can pay for and place. One it cannot
// pay for is first traced to what it lacks (AiWorld::lacking_cost): when that is a good a building
// makes (ai_producer_of(): steel, electronics, tools, an ore) the producer is built instead, itself
// traced the same way up to AiProducerDepth levels; if nothing in that chain can be paid for it is
// saved up for (nothing lower goes ahead), also when the cost is only split across inventories; one with no site is retried after
// AiSiteRetryInterval (AiMemory::need_retry_at) while the next goes ahead. `personality` scores
// the needs, `site_personality` (danger aversion, reach) chooses the sites, the margin and the
// rest come from `priorities`.
void expand(AiWorld& world, AiMemory& memory, const std::vector<AiBuildStep>& opening,
            const AiPersonality& personality, const AiPriorities& priorities,
            const AiPersonality& site_personality, FactionId faction, float clock);

} // namespace world
