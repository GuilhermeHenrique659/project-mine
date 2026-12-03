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

// How far (in tiles) around a mine's site its workers cannot walk to an AI looks no more for
// a mine: the rest of that ore node is cut off too. Other buildings only skip the tile itself
// (one bad spot near home must not block the base around it).
inline constexpr int AiUnreachableRadius = 16;

// How many sites an AI tries per decision before giving up on a step for a while.
inline constexpr int AiSiteAttempts = 4;

// How far (in tiles, from its headquarters' centre) an AI places buildings that need no ore.
inline constexpr int AiBuildRadius = 48;

// How many idle workers an AI keeps for construction when it staffs its buildings.
inline constexpr int AiBuilderReserve = 10;

// How many soldiers an AI keeps at most.
inline constexpr int AiArmySize = 12;

// How much of an ore an AI's storages may hold before it calls its miners back when other
// jobs lack workers.
inline constexpr int AiOreSurplus = 500;

// The share of its storages' slots an AI lets one good fill: at it the haulers of that ore's
// mines, or the workers of the factory making it, are called back, so every good keeps room
// (coal for the generators). They go back only once the good has fallen below
// AiStockResumeShare of its share, so they do not come and go.
inline constexpr float AiStockShare = 0.25f;
inline constexpr float AiStockResumeShare = 0.8f;

// How many haulers an AI keeps on each of its logistic routes, at least; a long route gets
// one per AiTilesPerHauler tiles of it, up to AiMaxHaulersPerRoute.
inline constexpr int AiTilesPerHauler = 12;
inline constexpr int AiMaxHaulersPerRoute = 8;
inline constexpr int AiHaulersPerRoute = 2;

// The share of its generators' power an AI keeps free: a new consumer that would leave less
// waits behind a coal generator, so a generator short of coal only dims the base.
inline constexpr float AiPowerMargin = 0.2f;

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
// iron mines, then the chain that arms soldiers: steelworks, electronic, tool, weapon and
// ammo factories and a barracks, with a second steelworks, three more iron mines and two more
// coal mines along the way. A step is done while the faction has as many buildings of its kind (on its ore)
// as the steps up to it ask for, so a lost building is built again.
const std::vector<AiBuildStep>& ai_build_order();

// Plays every AI faction (one per AiCommander), every AiThinkInterval, through the same
// requests the player's screen sends; it decides, the systems apply the rules:
// - staffs its finished workplaces that lack workers (WorkerAssignmentRequested), factories
//   before mines, always leaving AiBuilderReserve idle workers to build with; when its
//   factories or routes below their minimum still lack workers and none is left, it calls back the haulers routes have
//   beyond their minimum (mines' routes first), then the miners of an ore its storages
//   hold AiOreSurplus of (negative requests), for the next decision to staff them;
// - keeps haulers on each of its reachable logistic routes (one per AiTilesPerHauler tiles of
//   it, between AiHaulersPerRoute and AiMaxHaulersPerRoute), from the workers staffing left
//   idle beyond the builder reserve: every route its minimum before staffing, the extras
//   after
//   (HaulersRequested, in ai_haul_mode()), so its mines' ore reaches its storages and the
//   factories, generators and barracks get what they use;
// - while none of its buildings is under construction, asks for the first undone step of
//   its build order (ai_build_order() unless given another) that it can pay for (ai_payer())
//   and place; a step its generators could not power (a fuelled one counts only while it
//   runs) is preceded by a Coal Generator (or waits, while one of its generators waits for
//   fuel), one its workers could not staff (every job,
//   haulers and the builder reserve counted) by a House when it can pay for one (else it
//   is built understaffed: it still works, slower): for a mine, of the free spots
//   nearest the centres of up to AiSiteCandidates ore nodes of its ore within AiClaimRadius
//   of its headquarters (Terrain::nodes_near()), for anything else the free spot nearest the
//   headquarters within AiBuildRadius, the best by site_score() (near, away from enemy armies
//   on the ThreatMap, uncontested) (BuildRequested), always with a free walkway (a ring of
//   tiles without buildings) all round so nothing it builds gets boxed in, and only where
//   its workers can walk from
//   the headquarters (an ore node
//   they cannot reach is left out, AiUnreachableRadius around it; any other site only on that
//   very tile); a step with no site is not
//   looked for again before AiSiteRetryInterval, and is skipped once the faction has a finished
//   producer (before that it waits, keeping its ore for the first mine). An AI without a
//   finished headquarters does nothing.
// - recruits a soldier at each of its finished barracks that holds more weapons than it has
//   unarmed soldiers (a recruit fetches its weapon there, see ResupplySystem), while it has
//   fewer than AiArmySize soldiers (SoldierRecruitRequested).
// - attacks (attack()): with AiAttackArmySize armed soldiers (Weapon and Ammo, ai_military.hpp)
//   it sends all but the AiHomeGuard of them (UnitsAttackRequested; the ShootSystem walks an
//   ordered attacker up to its target) against the nearest finished enemy building holding
//   territory (the building that refused its mine's ore first), again after each target falls;
//   without a target or army, soldiers far from home walk back (UnitsMoveRequested).
// Everything passed must outlive it.
class AiSystem : public System {
public:
    AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
             const RouteNetwork& network, std::vector<AiBuildStep> order = ai_build_order());

    void update(float delta_time) override;

private:
    // The workers one decision may still give out, and how many haulers each route it sent
    // some to should have once they are hired (the report may or may not count them yet).
    struct Workforce {
        int available = 0;
        std::vector<std::pair<RouteKey, int>> haulers;
        // Workers its factories and the routes below their minimum haulers still lack.
        int short_of_workers = 0;
    };

    void think(FactionId faction);
    void staff(FactionId faction, Workforce& workforce);
    // Factories or routes short of workers with none to spare: calls extra haulers back, then
    // the miners of an ore in surplus, so the next decision can give them out.
    void rebalance(FactionId faction, Workforce& workforce);
    // One soldier per barracks holding a weapon for it, up to AiArmySize.
    void recruit(FactionId faction);
    // Haulers for its routes: their minimum, or (extra) as many as their length asks for.
    void haul(FactionId faction, bool extra, Workforce& workforce);
    void build(FactionId faction, core::EntityId headquarters);
    // Remembers the enemy building whose territory holds the centre of the nearest node of the step's ore, if one does.
    void note_blocker(FactionId faction, core::EntityId headquarters, const AiBuildStep& step);
    // Sends the attack group (armed soldiers but the home guard) against the target the army
    // may take, or walks soldiers far from home back to the headquarters.
    void attack(FactionId faction, core::EntityId headquarters);
    // The best-scoring (site_score) of the candidate sites for `step` that its workers can
    // walk to; the ones they cannot are remembered as cut off.
    std::optional<TileCoord> best_site(FactionId faction, core::EntityId headquarters,
                                       const AiBuildStep& step);

    core::Registry& registry_;
    event::EventBus& bus_;
    const Terrain& terrain_;
    const RouteNetwork& network_;
    std::vector<AiBuildStep> order_;
    float since_thought_ = 0.0f;
    ThreatMap threats_;
    AiPersonality personality_;
    float clock_ = 0.0f; // seconds played
    // When each faction may look again for a site for a build-order step (by index).
    std::map<std::pair<FactionId, std::size_t>, float> retry_at_;
    // Sites each faction found its workers cannot walk to (not saved: found again after a load).
    std::map<FactionId, std::vector<TileCoord>> cut_off_;
    // The enemy building whose territory last refused a faction the ore it wanted for a mine:
    // the attack goes for it first. Not saved: a load simply picks the nearest target again.
    std::map<FactionId, core::EntityId> blocker_;
};

} // namespace world
