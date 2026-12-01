#include "scene/world/core/ai/ai_system.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/logistics_report.hpp"
#include "scene/world/core/worker_report.hpp"

namespace world {

namespace {

bool same_step(const AiBuildStep& a, const AiBuildStep& b) {
    return a.type == b.type && a.ore == b.ore;
}

// How many buildings of `faction` (finished or not) the step stands for: of its type, and on
// its ore for a mine.
int built(const core::Registry& registry, const Terrain& terrain, FactionId faction,
          const AiBuildStep& step) {
    int count = 0;
    for (const core::Entity& entity : registry.entities()) {
        const Building* building = registry.get<Building>(entity.id);
        if (building == nullptr || building->type != step.type ||
            owner_of(registry, entity.id) != faction) {
            continue;
        }
        if (!step.ore || terrain.tile_at(building->tile) == *step.ore) {
            ++count;
        }
    }
    return count;
}

bool has_site(const core::Registry& registry, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<ConstructionSite>(entity.id) && owner_of(registry, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

// The centre tile of a building's footprint.
TileCoord centre_tile(const Building& building) {
    return {building.tile.x + building.size.width / 2, building.tile.y + building.size.height / 2};
}

} // namespace

const std::vector<AiBuildStep>& ai_build_order() {
    static const std::vector<AiBuildStep> order{
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Storage, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::CopperOre},
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Mine, TileType::Coal},
        {BuildingType::Mine, TileType::CopperOre},
    };
    return order;
}

AiSystem::AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                   const RouteNetwork& network)
    : registry_(registry), bus_(bus), terrain_(terrain), network_(network) {}

void AiSystem::update(float delta_time) {
    clock_ += delta_time;
    since_thought_ += delta_time;
    if (since_thought_ < AiThinkInterval) {
        return;
    }
    since_thought_ -= AiThinkInterval;
    std::set<FactionId> factions;
    registry_.each<AiCommander>(
        [&](core::EntityId id, AiCommander&) { factions.insert(owner_of(registry_, id)); });
    for (const FactionId faction : factions) {
        think(faction);
    }
}

void AiSystem::think(FactionId faction) {
    const core::EntityId headquarters = find_headquarters(registry_, faction);
    if (headquarters == 0) {
        return;
    }
    staff(faction);
    haul(faction);
    build(faction, headquarters);
}

void AiSystem::staff(FactionId faction) {
    const WorkerReport report = worker_report(registry_, faction);
    if (report.idle == 0) {
        return;
    }
    for (const WorkplaceEntry& workplace : report.workplaces) {
        if (workplace.assigned < workplace.needed) {
            bus_.publish(WorkerAssignmentRequested{workplace.id, workplace.needed - workplace.assigned});
        }
    }
}

void AiSystem::haul(FactionId faction) {
    for (const LogisticEntry& route : logistics_report(registry_, network_, faction)) {
        if (route.length > 0 && route.haulers < AiHaulersPerRoute) {
            bus_.publish(HaulersRequested{route.key, HaulMode::Take, AiHaulersPerRoute - route.haulers});
        }
    }
}

std::optional<TileCoord> AiSystem::reachable_site(FactionId faction, core::EntityId headquarters,
                                                  const AiBuildStep& step) {
    const Construction& construction = *find_construction(step.type);
    const TileCoord home = centre_tile(*registry_.get<Building>(headquarters));
    std::vector<TileCoord>& cut_off = cut_off_[faction];
    const SiteFilter accept = [&](TileCoord tile) {
        if (step.ore && terrain_.tile_at(tile) != *step.ore) {
            return false;
        }
        return std::none_of(cut_off.begin(), cut_off.end(), [tile](TileCoord off) {
            return std::hypot(static_cast<float>(tile.x - off.x), static_cast<float>(tile.y - off.y)) <
                   static_cast<float>(AiUnreachableRadius);
        });
    };
    for (int attempt = 0; attempt < AiSiteAttempts; ++attempt) {
        const auto site = nearest_site(registry_, terrain_, construction, faction, home,
                                       step.ore ? AiClaimRadius : AiBuildRadius, accept);
        if (!site || can_walk_to(registry_, terrain_, headquarters, *site)) {
            return site;
        }
        cut_off.push_back(*site);
    }
    return std::nullopt;
}

void AiSystem::build(FactionId faction, core::EntityId headquarters) {
    if (has_site(registry_, faction)) {
        return;
    }
    const std::vector<AiBuildStep>& order = ai_build_order();
    for (std::size_t index = 0; index < order.size(); ++index) {
        const AiBuildStep& step = order[index];
        int wanted = 0;
        for (std::size_t before = 0; before <= index; ++before) {
            wanted += same_step(order[before], step) ? 1 : 0;
        }
        const auto retry = retry_at_.find({faction, index});
        if (built(registry_, terrain_, faction, step) >= wanted ||
            (retry != retry_at_.end() && clock_ < retry->second)) {
            continue;
        }
        const Construction* construction = find_construction(step.type);
        if (construction == nullptr) {
            continue;
        }
        const core::EntityId payer = ai_payer(registry_, faction, construction->cost);
        if (payer == 0) {
            // Saving up for it: later steps wait their turn.
            return;
        }
        const auto site = reachable_site(faction, headquarters, step);
        if (!site) {
            // Nowhere to put it (no such ore nearby): the next step, and this one later.
            retry_at_[{faction, index}] = clock_ + AiSiteRetryInterval;
            continue;
        }
        bus_.publish(BuildRequested{step.type, *site, payer});
        return;
    }
}

} // namespace world
