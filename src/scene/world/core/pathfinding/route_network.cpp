#include "scene/world/core/pathfinding/route_network.hpp"

#include "scene/world/core/components/route_follower.hpp"

#include <algorithm>
#include <utility>

#include "logging/logger.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "text/parse.hpp"

namespace world {

namespace {

// Pipes are many and nobody works at a finished one: it only needs a route while built.
bool is_finished_pipe(const core::Registry& registry, core::EntityId id) {
    const Building* building = registry.get<Building>(id);
    return building != nullptr && building->type == BuildingType::Pipe &&
           !registry.has<ConstructionSite>(id);
}

// True while some follower is on the route (e.g. its builders walking home).
bool is_walked(const core::Registry& registry, RouteKey key) {
    for (const core::Entity& entity : registry.entities()) {
        const RouteFollower* follower = registry.get<RouteFollower>(entity.id);
        if (follower != nullptr && follower->route == key) {
            return true;
        }
    }
    return false;
}

} // namespace

std::vector<RouteRequest> HeadquartersRoutePlanner::plan(const core::Registry& registry) const {
    std::vector<RouteRequest> keys;
    for (const core::Entity& hq : registry.entities()) {
        const Building* headquarters = registry.get<Building>(hq.id);
        if (headquarters == nullptr || headquarters->type != BuildingType::Headquarters) {
            continue;
        }
        for (const core::Entity& entity : registry.entities()) {
            if (entity.id == hq.id || !registry.has<Building>(entity.id) ||
                !same_faction(registry, hq.id, entity.id)) {
                continue;
            }
            const RouteKey key{hq.id, entity.id};
            if (is_finished_pipe(registry, entity.id) && !is_walked(registry, key)) {
                continue;
            }
            keys.push_back({key, RouteKind::Worker});
        }
    }
    return keys;
}

namespace {

// A Logistic route of `cargo` from every `storage_type` building to each building of its
// faction that `wants` says takes that cargo.
template <typename Wants>
std::vector<RouteRequest> plan_logistic(const core::Registry& registry, BuildingType storage_type,
                                        RouteCargo cargo, Wants wants) {
    std::vector<RouteRequest> requests;
    for (const core::Entity& storage : registry.entities()) {
        const Building* building = registry.get<Building>(storage.id);
        if (building == nullptr || building->type != storage_type) {
            continue;
        }
        for (const core::Entity& target : registry.entities()) {
            if (registry.has<Building>(target.id) && wants(target.id) &&
                same_faction(registry, storage.id, target.id)) {
                requests.push_back({{storage.id, target.id}, RouteKind::Logistic, cargo});
            }
        }
    }
    return requests;
}

} // namespace

std::vector<RouteRequest> LogisticRoutePlanner::plan(const core::Registry& registry) const {
    return plan_logistic(registry, BuildingType::Storage, RouteCargo::Solid, [&](core::EntityId id) {
        const Generator* generator = registry.get<Generator>(id);
        const bool fuelled = generator != nullptr && generator->spec.input.has_value();
        return registry.has<Producer>(id) || fuelled || registry.has<Supply>(id) ||
               registry.has<Augmenter>(id);
    });
}

std::vector<RouteRequest> LiquidLogisticRoutePlanner::plan(const core::Registry& registry) const {
    return plan_logistic(registry, BuildingType::LiquidStorage, RouteCargo::Liquid,
                         [&](core::EntityId id) {
                             const BuildingType type = registry.get<Building>(id)->type;
                             return registry.has<LiquidInventory>(id) &&
                                    type != BuildingType::LiquidStorage && type != BuildingType::Pipe;
                         });
}

CompositeRoutePlanner::CompositeRoutePlanner(std::vector<std::unique_ptr<RoutePlanner>> planners)
    : planners_(std::move(planners)) {}

std::vector<RouteRequest> CompositeRoutePlanner::plan(const core::Registry& registry) const {
    std::vector<RouteRequest> requests;
    for (const auto& planner : planners_) {
        auto planned = planner->plan(registry);
        requests.insert(requests.end(), planned.begin(), planned.end());
    }
    return requests;
}

std::unique_ptr<RoutePlanner> default_route_planner() {
    std::vector<std::unique_ptr<RoutePlanner>> planners;
    planners.push_back(std::make_unique<HeadquartersRoutePlanner>());
    planners.push_back(std::make_unique<LogisticRoutePlanner>());
    planners.push_back(std::make_unique<LiquidLogisticRoutePlanner>());
    return std::make_unique<CompositeRoutePlanner>(std::move(planners));
}

RouteNetwork::RouteNetwork(std::unique_ptr<RoutePlanner> planner, int max_search_nodes)
    : planner_(std::move(planner)), max_search_nodes_(max_search_nodes) {}

void RouteNetwork::rebuild(const core::Registry& registry, const Terrain& terrain) {
    // A building gone may open a way an unreachable route lacked; buildings added only block.
    std::vector<core::EntityId> buildings;
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<Building>(entity.id)) {
            buildings.push_back(entity.id);
        }
    }
    const bool lost_a_building = !std::includes(buildings.begin(), buildings.end(),
                                                known_buildings_.begin(), known_buildings_.end());
    known_buildings_ = std::move(buildings);

    std::vector<Route> previous = std::move(routes_);
    routes_.clear();
    searched_ = 0;
    for (const RouteRequest& request : planner_->plan(registry)) {
        const RouteKey key = request.key;
        const Building* from = registry.get<Building>(key.from);
        const Building* to = registry.get<Building>(key.to);
        if (from == nullptr || to == nullptr) {
            continue;
        }
        // The route's own buildings can be walked through (it starts and ends inside them).
        const BlockedFn is_blocked = [&](TileCoord tile) {
            const core::EntityId occupant = building_at(registry, tile);
            if (occupant != 0) {
                return occupant != key.from && occupant != key.to;
            }
            return terrain.tile_at(tile) == TileType::Water;
        };
        // Kept when nothing was built on its path (or, unreachable, while nothing was removed):
        // searching again would find the same.
        const auto kept = std::find_if(previous.begin(), previous.end(), [&](const Route& route) {
            if (!(route.key == key) || route.kind != request.kind || route.cargo != request.cargo) {
                return false;
            }
            if (!route.reachable()) {
                return !lost_a_building;
            }
            if (std::any_of(route.tiles.begin(), route.tiles.end(), is_blocked)) {
                return false;
            }
            // A diagonal step past a new building's corner is refused too, as find_path would.
            for (std::size_t step = 1; step < route.tiles.size(); ++step) {
                const TileCoord at = route.tiles[step - 1];
                const TileCoord next = route.tiles[step];
                if (at.x != next.x && at.y != next.y &&
                    (is_blocked({next.x, at.y}) || is_blocked({at.x, next.y}))) {
                    return false;
                }
            }
            return true;
        });
        if (kept != previous.end()) {
            routes_.push_back(std::move(*kept));
            continue;
        }
        ++searched_;
        auto path = find_path(from->tile, to->tile, is_blocked, max_search_nodes_);
        routes_.push_back({key, path ? std::move(*path) : std::vector<TileCoord>{}, request.kind,
                           request.cargo});
    }
    ++revision_;

    const auto unreachable = std::count_if(routes_.begin(), routes_.end(),
                                           [](const Route& route) { return !route.reachable(); });
    logging::info("Routes recalculated (revision " + text::format(revision_) + "): " +
                  text::format(routes_.size()) + " routes (" + text::format(searched_) + " searched), " +
                  text::format(unreachable) + " unreachable");
}

const Route* RouteNetwork::find(RouteKey key) const {
    const auto found =
        std::find_if(routes_.begin(), routes_.end(), [key](const Route& route) { return route.key == key; });
    return found == routes_.end() ? nullptr : &*found;
}

} // namespace world
