#pragma once

#include <vector>

#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/brain/ai_memory.hpp"
#include "scene/world/core/ai/brain/build_order.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// 4X phase 2, expand: growing the base along its build order.
//
// While none of its buildings is under construction, asks for the first undone step of the
// order that it can pay for (payer_for()) and place (BuildRequested). A step its generators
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
void expand(AiWorld& world, AiMemory& memory, const std::vector<AiBuildStep>& order,
            const AiPersonality& personality, float power_margin, FactionId faction, float clock);

} // namespace world
