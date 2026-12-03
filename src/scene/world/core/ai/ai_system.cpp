#include "scene/world/core/ai/ai_system.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>

#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/systems/production_system.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/logistics_report.hpp"
#include "scene/world/core/occupancy.hpp"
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

// Whether the faction has a finished building that produces (its income).
bool has_producer(const core::Registry& registry, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<Producer>(entity.id) && !registry.has<ConstructionSite>(entity.id) &&
            owner_of(registry, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

// Whether `faction`'s generators could not feed its consumers (finished or being built) plus
// a new `type` and still keep `margin` (a share) of their power free. A fuelled generator only
// counts while it runs: one without fuel gives nothing.
bool power_short(const core::Registry& registry, FactionId faction, BuildingType type,
                 float margin = AiPowerMargin) {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return false;
    }
    const auto* consumer = construction->blueprint.find<PowerConsumer>();
    if (consumer == nullptr || consumer->demand_kw <= 0.0f) {
        return false;
    }
    float supply = 0.0f;
    float demand = consumer->demand_kw;
    for (const core::Entity& entity : registry.entities()) {
        if (owner_of(registry, entity.id) != faction) {
            continue;
        }
        const auto* generator = registry.get<Generator>(entity.id);
        const bool gives = generator != nullptr && !registry.has<ConstructionSite>(entity.id) &&
                           (!generator->spec.input || generator->running);
        if (gives) {
            supply += generator->spec.power_kw;
        }
        if (const auto* drain = registry.get<PowerConsumer>(entity.id)) {
            demand += drain->demand_kw;
        }
    }
    return demand > supply * (1.0f - margin);
}

// Whether `destination` is a fuelled generator: its route carries the base's power.
bool feeds_generator(const core::Registry& registry, core::EntityId destination) {
    const auto* generator = registry.get<Generator>(destination);
    return generator != nullptr && generator->spec.input.has_value();
}

// Whether `faction` has a finished fuelled generator still waiting for its fuel.
bool generator_starving(const core::Registry& registry, FactionId faction) {
    for (const core::Entity& entity : registry.entities()) {
        const auto* generator = registry.get<Generator>(entity.id);
        if (generator != nullptr && generator->spec.input && !generator->running &&
            !registry.has<ConstructionSite>(entity.id) && owner_of(registry, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

// Whether `faction`'s workers (and those its houses being built will bring) could not fill
// every job it has (staffing, haulers, the builder reserve) plus a new `type`'s staffing.
bool workers_short(const core::Registry& registry, FactionId faction, BuildingType type) {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return false;
    }
    const auto* staffing = construction->blueprint.find<Staffing>();
    if (staffing == nullptr || staffing->needed <= 0) {
        return false;
    }
    int workers = 0;
    int jobs = AiBuilderReserve + staffing->needed;
    for (const core::Entity& entity : registry.entities()) {
        if (owner_of(registry, entity.id) != faction) {
            continue;
        }
        workers += registry.has<Worker>(entity.id) ? 1 : 0;
        jobs += registry.has<Hauler>(entity.id) ? 1 : 0;
        if (const auto* needs = registry.get<Staffing>(entity.id)) {
            jobs += needs->needed;
        }
        const auto* housing = registry.get<Housing>(entity.id);
        if (housing != nullptr && registry.has<ConstructionSite>(entity.id)) {
            workers += housing->workers;
        }
    }
    return jobs > workers;
}

// Whether no building stands on the ring of tiles around a footprint of `size` on `origin`:
// what the AI builds keeps a walkway all round, so it never boxes anything in.
bool has_walkway(const core::Registry& registry, TileCoord origin, TileSize size) {
    for (int y = origin.y - 1; y <= origin.y + size.height; ++y) {
        for (int x = origin.x - 1; x <= origin.x + size.width; ++x) {
            const bool ring = x == origin.x - 1 || x == origin.x + size.width || y == origin.y - 1 ||
                              y == origin.y + size.height;
            if (ring && building_at(registry, {x, y}) != 0) {
                return false;
            }
        }
    }
    return true;
}

// Whether the building makes goods from inputs (a factory, as opposed to a mine).
bool is_factory(const core::Registry& registry, core::EntityId id) {
    const Producer* producer = registry.get<Producer>(id);
    return producer != nullptr && !producer->recipe.inputs.empty();
}

// How much of `item` the faction's storages hold.
int stock_of(const core::Registry& registry, FactionId faction, Item item) {
    int count = 0;
    for (const core::Entity& entity : registry.entities()) {
        const Building* building = registry.get<Building>(entity.id);
        const SolidInventory* inventory = registry.get<SolidInventory>(entity.id);
        if (building != nullptr && building->type == BuildingType::Storage && inventory != nullptr &&
            owner_of(registry, entity.id) == faction) {
            count += inventory->count(item);
        }
    }
    return count;
}

// How much room `item` takes in `faction`'s storages, as a share of the slots AiStockShare
// gives one good (1 = its whole share); nullopt without storages.
std::optional<float> stock_fill(const core::Registry& registry, FactionId faction, Item item) {
    std::size_t slots = 0;
    std::size_t taken = 0;
    for (const core::Entity& entity : registry.entities()) {
        const Building* storage = registry.get<Building>(entity.id);
        const SolidInventory* inventory = registry.get<SolidInventory>(entity.id);
        if (storage == nullptr || storage->type != BuildingType::Storage || inventory == nullptr ||
            owner_of(registry, entity.id) != faction) {
            continue;
        }
        slots += inventory->capacity();
        for (const auto& slot : inventory->slots()) {
            taken += slot && slot->item.type == item.type ? 1 : 0;
        }
    }
    const auto share = static_cast<float>(static_cast<int>(static_cast<float>(slots) * AiStockShare));
    if (share <= 0.0f) {
        return std::nullopt;
    }
    return static_cast<float>(taken) / share;
}

// The good `building` makes that ends up in the storages: a mine's ore, a factory's output.
std::optional<Item> product_of(const core::Registry& registry, const Terrain& terrain, core::EntityId building) {
    const Producer* producer = registry.get<Producer>(building);
    const Building* placed = registry.get<Building>(building);
    if (producer == nullptr || placed == nullptr) {
        return std::nullopt;
    }
    if (producer->recipe.inputs.empty()) {
        return item_from_tile(terrain.tile_at(placed->tile));
    }
    return producer->recipe.output;
}

// The fill (see stock_fill) of what `building` makes, nullopt when it makes no stored good.
std::optional<float> product_fill(const core::Registry& registry, const Terrain& terrain, FactionId faction,
                                  core::EntityId building) {
    const std::optional<Item> product = product_of(registry, terrain, building);
    if (!product || product->category != ItemCategory::Solid) {
        return std::nullopt;
    }
    return stock_fill(registry, faction, *product);
}

// The centre tile of a building's footprint.
TileCoord centre_tile(const Building& building) {
    return building_centre(building);
}

} // namespace

const std::vector<AiBuildStep>& ai_build_order() {
    static const std::vector<AiBuildStep> order{
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Storage, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::CopperOre},
        {BuildingType::Mine, TileType::IronOre},   {BuildingType::Mine, TileType::Coal},
        {BuildingType::Mine, TileType::CopperOre},
        // The chain to arm soldiers: steel, electronics, tools, then weapons, ammo and the
        // barracks they stock (houses and generators come as the guards ask for them). Steel
        // and electronics eat iron ore, steelworks and generators coal: more of both mines.
        {BuildingType::Steelworks, std::nullopt},  {BuildingType::Mine, TileType::IronOre},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::IronOre},
        {BuildingType::ElectronicFactory, std::nullopt},
        {BuildingType::ToolFactory, std::nullopt}, {BuildingType::Steelworks, std::nullopt},
        {BuildingType::Mine, TileType::Coal},      {BuildingType::Mine, TileType::IronOre},
        {BuildingType::WeaponFactory, std::nullopt}, {BuildingType::AmmoFactory, std::nullopt},
        {BuildingType::Barracks, std::nullopt},
    };
    return order;
}

AiSystem::AiSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                   const RouteNetwork& network, std::vector<AiBuildStep> order)
    : registry_(registry), bus_(bus), terrain_(terrain), network_(network), order_(std::move(order)) {}

void AiSystem::update(float delta_time) {
    clock_ += delta_time;
    since_thought_ += delta_time;
    if (since_thought_ < AiThinkInterval) {
        return;
    }
    since_thought_ -= AiThinkInterval;
    threats_.rebuild(registry_);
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
    // Goods that nobody carries are no use: every route its first haulers, then the jobs,
    // then the long routes their extra haulers.
    // One budget for the whole decision: the idle workers, the builders' reserve aside.
    Workforce workforce{worker_report(registry_, faction).idle - AiBuilderReserve, {}};
    haul(faction, false, workforce);
    staff(faction, workforce);
    haul(faction, true, workforce);
    rebalance(faction, workforce);
    build(faction, headquarters);
    recruit(faction);
    attack(faction, headquarters);
}

void AiSystem::staff(FactionId faction, Workforce& workforce) {
    // Factories first: they turn the mines' ore into what the base needs.
    std::vector<WorkplaceEntry> workplaces = worker_report(registry_, faction).workplaces;
    std::stable_partition(workplaces.begin(), workplaces.end(),
                          [this](const WorkplaceEntry& workplace) { return is_factory(registry_, workplace.id); });
    for (const WorkplaceEntry& workplace : workplaces) {
        // A factory whose product fills its share of the storages: its workers come back, and
        // it stays empty until the stock has fallen well below it (mines: see haul()).
        if (is_factory(registry_, workplace.id)) {
            if (const auto fill = product_fill(registry_, terrain_, faction, workplace.id)) {
                if (*fill >= 1.0f) {
                    if (workplace.assigned > 0) {
                        bus_.publish(WorkerAssignmentRequested{workplace.id, -workplace.assigned});
                    }
                    continue;
                }
                if (*fill >= AiStockResumeShare && workplace.assigned == 0) {
                    continue;
                }
            }
        }
        const int short_by = workplace.needed - workplace.assigned;
        const int sent = std::min(short_by, std::max(workforce.available, 0));
        if (sent > 0) {
            bus_.publish(WorkerAssignmentRequested{workplace.id, sent});
            workforce.available -= sent;
        }
        if (is_factory(registry_, workplace.id)) {
            workforce.short_of_workers += short_by - std::max(sent, 0);
        }
    }
}

void AiSystem::rebalance(FactionId faction, Workforce& workforce) {
    int wanted = workforce.short_of_workers;
    if (wanted <= 0 || workforce.available > 0) {
        return;
    }
    // Extra haulers first (above a route's minimum), from the mines' routes before the others;
    // never a generator's: its coal is the base's power.
    std::vector<LogisticEntry> routes = logistics_report(registry_, network_, faction);
    std::stable_partition(routes.begin(), routes.end(), [this](const LogisticEntry& route) {
        return ai_haul_mode(registry_, route.key.to) == HaulMode::Take;
    });
    for (const LogisticEntry& route : routes) {
        if (route.cargo != RouteCargo::Solid || feeds_generator(registry_, route.key.to)) {
            continue;
        }
        const int extra = std::min(route.haulers - AiHaulersPerRoute, wanted);
        if (extra > 0) {
            bus_.publish(HaulersRequested{route.key, ai_haul_mode(registry_, route.key.to), -extra});
            wanted -= extra;
        }
        if (wanted <= 0) {
            return;
        }
    }
    // Then the miners of an ore its storages already have plenty of.
    for (const WorkplaceEntry& workplace : worker_report(registry_, faction).workplaces) {
        if (wanted <= 0) {
            return;
        }
        const Building* building = registry_.get<Building>(workplace.id);
        const Producer* producer = registry_.get<Producer>(workplace.id);
        if (building == nullptr || producer == nullptr || !producer->recipe.inputs.empty() ||
            workplace.assigned == 0) {
            continue;
        }
        const std::optional<Item> ore = item_from_tile(terrain_.tile_at(building->tile));
        if (!ore || stock_of(registry_, faction, *ore) < AiOreSurplus) {
            continue;
        }
        bus_.publish(WorkerAssignmentRequested{workplace.id, -workplace.assigned});
        wanted -= workplace.assigned;
    }
}

void AiSystem::recruit(FactionId faction) {
    int soldiers = 0;
    int unarmed = 0;
    registry_.each<Soldier>([&](core::EntityId id, Soldier&) {
        if (owner_of(registry_, id) != faction) {
            return;
        }
        ++soldiers;
        const auto* carried = registry_.get<SolidInventory>(id);
        unarmed += carried == nullptr || carried->count(items::Weapon) == 0 ? 1 : 0;
    });
    if (soldiers >= AiArmySize) {
        return;
    }
    // A recruit comes out empty-handed and fetches its weapon from a barracks of its own: only
    // while one holds a weapon for it beyond those the unarmed soldiers are waiting for.
    registry_.each<Recruiter, SolidInventory>([&](core::EntityId id, Recruiter&, SolidInventory& stock) {
        if (soldiers >= AiArmySize || owner_of(registry_, id) != faction ||
            registry_.has<ConstructionSite>(id) || stock.count(items::Weapon) <= unarmed) {
            return;
        }
        bus_.publish(SoldierRecruitRequested{id});
        ++soldiers;
        ++unarmed;
    });
}

HaulMode ai_haul_mode(const core::Registry& registry, core::EntityId destination) {
    const Producer* producer = registry.get<Producer>(destination);
    if (producer == nullptr) {
        return HaulMode::Put; // a supply or a fuelled generator only receives
    }
    return producer->recipe.inputs.empty() ? HaulMode::Take : HaulMode::Both;
}

void AiSystem::haul(FactionId faction, bool extra, Workforce& workforce) {
    // The generators' routes first: without their coal the whole base slows down.
    std::vector<LogisticEntry> routes = logistics_report(registry_, network_, faction);
    std::stable_partition(routes.begin(), routes.end(), [this](const LogisticEntry& route) {
        return feeds_generator(registry_, route.key.to);
    });
    for (const LogisticEntry& route : routes) {
        if (route.cargo != RouteCargo::Solid || route.length == 0 || (extra && workforce.available <= 0)) {
            continue;
        }
        // An ore filling its share of the storages: its haulers come back (leaving room for
        // the other goods), and stay off until the stock has fallen well below it.
        if (const auto fill = ai_haul_mode(registry_, route.key.to) == HaulMode::Take
                                  ? product_fill(registry_, terrain_, faction, route.key.to)
                                  : std::nullopt) {
            if (*fill >= 1.0f) {
                if (!extra && route.haulers > 0) {
                    bus_.publish(HaulersRequested{route.key, ai_haul_mode(registry_, route.key.to), -route.haulers});
                }
                continue;
            }
            if (*fill >= AiStockResumeShare && route.haulers == 0) {
                continue;
            }
        }
        // A hauler loops its route: a longer one needs more of them to move as much.
        const int per_length = (static_cast<int>(route.length) + AiTilesPerHauler - 1) / AiTilesPerHauler;
        const int wanted =
            extra ? std::clamp(per_length, AiHaulersPerRoute, AiMaxHaulersPerRoute) : AiHaulersPerRoute;
        auto sent_before = std::find_if(workforce.haulers.begin(), workforce.haulers.end(),
                                        [&](const auto& sent) { return sent.first == route.key; });
        // The hauler request is handled on publish, so a fresh report may already count the
        // haulers sent earlier in this decision: never count them twice.
        const int already =
            std::max(route.haulers, sent_before == workforce.haulers.end() ? 0 : sent_before->second);
        const int sent = std::max(std::min(wanted - already, workforce.available), 0);
        if (!extra) {
            // A route below its minimum is as short of workers as an idle factory (a route
            // above it lacks nothing).
            workforce.short_of_workers += std::max(wanted - already - sent, 0);
        }
        if (sent == 0) {
            continue;
        }
        bus_.publish(HaulersRequested{route.key, ai_haul_mode(registry_, route.key.to), sent});
        workforce.available -= sent;
        if (sent_before == workforce.haulers.end()) {
            workforce.haulers.emplace_back(route.key, already + sent);
        } else {
            sent_before->second = already + sent;
        }
    }
}

std::optional<TileCoord> AiSystem::best_site(FactionId faction, core::EntityId headquarters,
                                             const AiBuildStep& step) {
    const Construction& construction = *find_construction(step.type);
    const TileCoord home = centre_tile(*registry_.get<Building>(headquarters));
    std::vector<TileCoord>& cut_off = cut_off_[faction];
    // A cut-off ore node is left out whole; near home only the very tile.
    const float cut_off_radius = step.ore ? static_cast<float>(AiUnreachableRadius) : 1.0f;
    const SiteFilter accept = [&](TileCoord tile) {
        if ((step.ore && terrain_.tile_at(tile) != *step.ore) ||
            !has_walkway(registry_, tile, construction.size)) {
            return false;
        }
        return std::none_of(cut_off.begin(), cut_off.end(), [&](TileCoord off) {
            return std::hypot(static_cast<float>(tile.x - off.x), static_cast<float>(tile.y - off.y)) <
                   cut_off_radius;
        });
    };
    // A mine: the free spot nearest the centre of each of the nearest nodes of its ore;
    // anything else: the free spot nearest home.
    std::vector<TileCoord> sites;
    if (!step.ore) {
        if (const auto site = nearest_site(registry_, terrain_, construction, faction, home, AiBuildRadius, accept)) {
            sites.push_back(*site);
        }
    }
    for (const OreNode& node : step.ore ? terrain_.nodes_near(home, static_cast<float>(AiClaimRadius))
                                        : std::vector<OreNode>{}) {
        if (node.type != *step.ore || static_cast<int>(sites.size()) >= AiSiteCandidates) {
            continue;
        }
        const TileCoord centre{static_cast<int>(std::round(node.x)), static_cast<int>(std::round(node.y))};
        const int reach = static_cast<int>(std::ceil(node.radius * OreNodeShapeMax)) + 1;
        if (const auto site = nearest_site(registry_, terrain_, construction, faction, centre, reach, accept)) {
            sites.push_back(*site);
        }
    }
    // Best first; equal scores keep the nearest first.
    const SiteContext context{registry_, threats_, faction, home};
    std::vector<float> scores;
    for (const TileCoord site : sites) {
        scores.push_back(site_score(context, site, personality_));
    }
    std::vector<std::size_t> order(sites.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return scores[a] > scores[b]; });
    int tried = 0;
    for (const std::size_t index : order) {
        if (tried++ >= AiSiteAttempts) {
            break;
        }
        if (can_walk_to(registry_, terrain_, headquarters, sites[index])) {
            return sites[index];
        }
        cut_off.push_back(sites[index]);
    }
    return std::nullopt;
}

void AiSystem::note_blocker(FactionId faction, core::EntityId headquarters, const AiBuildStep& step) {
    // The wanted site of a mine is the nearest node of its ore: when another faction's
    // territory holds the node's centre, that faction's building is what blocks it.
    const TileCoord home = centre_tile(*registry_.get<Building>(headquarters));
    for (const OreNode& node : terrain_.nodes_near(home, static_cast<float>(AiClaimRadius))) {
        if (node.type != *step.ore) {
            continue;
        }
        const TileCoord centre{static_cast<int>(std::round(node.x)), static_cast<int>(std::round(node.y))};
        if (const core::EntityId blocker = blocking_building(registry_, faction, centre)) {
            blocker_[faction] = blocker;
        }
        return;
    }
}

void AiSystem::attack(FactionId faction, core::EntityId headquarters) {
    const TileCoord home = centre_tile(*registry_.get<Building>(headquarters));
    const std::vector<core::EntityId> armed = armed_soldiers(registry_, faction);
    const std::vector<core::EntityId> group = attack_group(armed);
    const core::EntityId target =
        group.empty() ? 0 : choose_target(registry_, faction, home, blocker_[faction]);
    if (target != 0) {
        // Only those not already on it: an order given again would restart their walk.
        std::vector<core::EntityId> sent;
        for (const core::EntityId soldier : group) {
            const auto* order = registry_.get<AttackOrder>(soldier);
            if (order == nullptr || order->target != target) {
                sent.push_back(soldier);
            }
        }
        if (!sent.empty()) {
            bus_.publish(UnitsAttackRequested{sent, target});
        }
        return;
    }
    // No target or no army: whoever stands far from home, idle, walks back to it.
    std::vector<core::EntityId> returning;
    for (const core::EntityId soldier : armed) {
        const auto* position = registry_.get<Position>(soldier);
        if (position == nullptr || registry_.has<PathFollower>(soldier) || registry_.has<ResupplyOrder>(soldier)) {
            continue;
        }
        const TileCoord at = tile_containing(position->point);
        const float away = std::hypot(static_cast<float>(at.x - home.x), static_cast<float>(at.y - home.y));
        if (away > static_cast<float>(AiRallyRadius)) {
            returning.push_back(soldier);
        }
    }
    if (!returning.empty()) {
        bus_.publish(UnitsMoveRequested{returning, home});
    }
}

void AiSystem::build(FactionId faction, core::EntityId headquarters) {
    if (has_site(registry_, faction)) {
        return;
    }
    const std::vector<AiBuildStep>& order = order_;
    for (std::size_t index = 0; index < order.size(); ++index) {
        const AiBuildStep& step = order[index];
        int wanted = 0;
        for (std::size_t before = 0; before <= index; ++before) {
            wanted += same_step(order[before], step) ? 1 : 0;
        }
        if (built(registry_, terrain_, faction, step) >= wanted) {
            continue;
        }
        const auto retry = retry_at_.find({faction, index});
        if (retry != retry_at_.end() && clock_ < retry->second) {
            // Looked for in vain not long ago: the next step meanwhile, once something earns.
            if (!has_producer(registry_, faction)) {
                return;
            }
            continue;
        }
        // Power and hands first: a building the faction could not feed or staff waits behind a
        // coal generator or a house.
        AiBuildStep chosen = step;
        if (power_short(registry_, faction, step.type)) {
            // A generator waiting for its fuel will cover it soon; another would starve too.
            if (generator_starving(registry_, faction)) {
                return;
            }
            const bool generator_affordable =
                ai_payer(registry_, faction, find_construction(BuildingType::CoalGenerator)->cost) != 0;
            if (!generator_affordable && power_short(registry_, faction, step.type, 0.0f)) {
                // Neither a generator nor the power for it: saving up.
                return;
            }
            // Without the means for a generator (its steel comes from the steelworks) a
            // building that still fits the supply goes ahead, eating into the margin.
            if (generator_affordable) {
                chosen = {BuildingType::CoalGenerator, std::nullopt};
            }
        } else if (workers_short(registry_, faction, step.type) &&
                   ai_payer(registry_, faction, find_construction(BuildingType::House)->cost) != 0) {
            // Without the means for a house the step goes ahead understaffed: it still works,
            // slower, and may be what pays for houses (a steelworks).
            chosen = {BuildingType::House, std::nullopt};
        }
        const Construction* construction = find_construction(chosen.type);
        if (construction == nullptr) {
            continue;
        }
        const core::EntityId payer = ai_payer(registry_, faction, construction->cost);
        if (payer == 0) {
            // Saving up for it: later steps wait their turn.
            return;
        }
        const auto site = best_site(faction, headquarters, chosen);
        if (chosen.ore) {
            note_blocker(faction, headquarters, chosen);
        }
        if (!site) {
            // Nowhere to put it (no such ore nearby): this one later. The next step meanwhile,
            // once something earns: before that, skipping ahead would spend the first mine's ore.
            retry_at_[{faction, index}] = clock_ + AiSiteRetryInterval;
            if (!has_producer(registry_, faction)) {
                return;
            }
            continue;
        }
        bus_.publish(BuildRequested{chosen.type, *site, payer});
        return;
    }
}

} // namespace world
