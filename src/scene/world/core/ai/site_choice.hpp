#pragma once

#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/ai/threat_map.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// How an AI weighs a site. The default is a cautious expander; other personalities (greedy,
// aggressive) are other weights.
struct AiPersonality {
    // Tiles at which distance halves a site's appeal.
    float distance_scale = 40.0f;
    // How much each point of enemy strength near a site (see ThreatMap) cuts its appeal.
    float danger_aversion = 1.0f;
    // The share of its appeal a site keeps when another faction builds within AiContestRadius.
    float contest_penalty = 0.3f;
    // 0..1 (from the faction's AiCommander; used by the brain from step d of the AI split).
    float aggressiveness = 0.5f;
    float conservativeness = 0.5f;
};

// How many ore nodes (one site on each) an AI weighs for a mine.
inline constexpr int AiSiteCandidates = 5;

// How far (in tiles) around a site enemy armies count against it.
inline constexpr int AiDangerRadius = 24;

// How far (in tiles) around a site another faction's building makes it contested.
inline constexpr int AiContestRadius = 16;

// What a site is judged against: the world, its armies, the faction choosing and its home
// (the centre tile of its headquarters).
struct SiteContext {
    const core::Registry& registry;
    const ThreatMap& threats;
    FactionId faction;
    TileCoord home;
};

// How much the faction wants to build on `site` (higher is better, above 0):
// 1 / (1 + distance / distance_scale) / (1 + danger_aversion * danger within AiDangerRadius),
// times contest_penalty when another faction has a building within AiContestRadius.
float site_score(const SiteContext& context, TileCoord site, const AiPersonality& personality);

} // namespace world
