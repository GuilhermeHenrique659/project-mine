#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/ai/threat_map.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Seconds between two decisions of an AI.
inline constexpr float AiThinkInterval = 1.0f;

// How far (in tiles, from its headquarters' centre) an AI looks for ore to claim: far enough
// that each kind of ore is almost always within reach (scattered nodes are sparse).
inline constexpr int AiClaimRadius = 200;

// Seconds before an AI looks again for a site for a step it found none for (searching the
// whole claim radius is costly, and the land rarely changes).
inline constexpr float AiSiteRetryInterval = 30.0f;

// How far (in tiles) around a site its workers cannot walk to an AI looks no more: the rest of
// that ore node is cut off too.
inline constexpr int AiUnreachableRadius = 16;

// How many sites an AI tries per decision before giving up on a step for a while.
inline constexpr int AiSiteAttempts = 4;

// How far (in tiles, from its headquarters' centre) an AI places buildings that need no ore.
inline constexpr int AiBuildRadius = 24;

// How many Take haulers an AI keeps on each of its logistic routes.
inline constexpr int AiHaulersPerRoute = 2;

// One step of an AI's build order: a building, on a kind of ore for a mine.
struct AiBuildStep {
    BuildingType type = BuildingType::Mine;
    std::optional<TileType> ore = std::nullopt;
};

// How an AI hauls on a logistic route to `destination`: Take from what only makes goods (a
// mine), Both for what makes goods from inputs (a factory), Put to what only receives (a
// supply, a fuelled generator).
HaulMode ai_haul_mode(const core::Registry& registry, core::EntityId destination);

// The order an AI builds its base in: an iron mine, a storage, then coal, copper and more
// iron mines. A step is done while the faction has as many buildings of its kind (on its ore)
// as the steps up to it ask for, so a lost building is built again.
const std::vector<AiBuildStep>& ai_build_order();

// Plays every AI faction (one per AiCommander), every AiThinkInterval, through the same
// requests the player's screen sends; it decides, the systems apply the rules:
// - staffs its finished workplaces that lack workers (WorkerAssignmentRequested);
// - keeps AiHaulersPerRoute haulers on each of its reachable logistic routes
//   (HaulersRequested, in ai_haul_mode()), so its mines' ore reaches its storages and the
//   factories, generators and barracks get what they use;
// - while none of its buildings is under construction, asks for the first undone step of
//   ai_build_order() that it can pay for (ai_payer()) and place: for a mine, of the free spots
//   nearest the centres of up to AiSiteCandidates ore nodes of its ore within AiClaimRadius
//   of its headquarters (Terrain::nodes_near()), for anything else the free spot nearest the
//   headquarters within AiBuildRadius, the best by site_score() (near, away from enemy armies
//   on the ThreatMap, uncontested) (BuildRequested), and only where its workers can walk from
//   the headquarters (an ore node
//   they cannot reach is left out, AiUnreachableRadius around it); a step with no site is not
//   looked for again before AiSiteRetryInterval, and is skipped once the faction has a finished
//   producer (before that it waits, keeping its ore for the first mine). An AI without a
//   finished headquarters does nothing.
// Everything passed must outlive it.
class AiSystem : public System {
public:
    AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
             const RouteNetwork& network);

    void update(float delta_time) override;

private:
    void think(FactionId faction);
    void staff(FactionId faction);
    void haul(FactionId faction);
    void build(FactionId faction, core::EntityId headquarters);
    // The best-scoring (site_score) of the candidate sites for `step` that its workers can
    // walk to; the ones they cannot are remembered as cut off.
    std::optional<TileCoord> best_site(FactionId faction, core::EntityId headquarters,
                                       const AiBuildStep& step);

    core::Registry& registry_;
    event::EventBus& bus_;
    const Terrain& terrain_;
    const RouteNetwork& network_;
    float since_thought_ = 0.0f;
    ThreatMap threats_;
    AiPersonality personality_;
    float clock_ = 0.0f; // seconds played
    // When each faction may look again for a site for a build-order step (by index).
    std::map<std::pair<FactionId, std::size_t>, float> retry_at_;
    // Sites each faction found its workers cannot walk to (not saved: found again after a load).
    std::map<FactionId, std::vector<TileCoord>> cut_off_;
};

} // namespace world
