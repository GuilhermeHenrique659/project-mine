#include "scene/world/core/ai/api/registry_ai_world.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>

#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/selection.hpp"
#include "scene/world/core/systems/augment_system.hpp"
#include "scene/world/core/systems/production_system.hpp"

namespace world {

RegistryAiWorld::RegistryAiWorld(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                                 const RouteNetwork& network, const FogOfWar* fog)
    : registry_(registry), bus_(bus), terrain_(terrain), network_(network), fog_(fog) {}

void RegistryAiWorld::refresh() {
    threats_.rebuild(registry_, fog_);
}

void RegistryAiWorld::send(const AiCommand& command) {
    struct Publish {
        event::EventBus& bus;
        void operator()(const AssignWorkers& c) const { bus.publish(WorkerAssignmentRequested{c.workplace, c.count}); }
        void operator()(const RequestHaulers& c) const { bus.publish(HaulersRequested{c.route, c.mode, c.count}); }
        void operator()(const Build& c) const { bus.publish(BuildRequested{c.type, c.tile, c.payer}); }
        void operator()(const Recruit& c) const { bus.publish(SoldierRecruitRequested{c.barracks}); }
        void operator()(const Attack& c) const { bus.publish(UnitsAttackRequested{c.units, c.target}); }
        void operator()(const Move& c) const { bus.publish(UnitsMoveRequested{c.units, c.tile}); }
        void operator()(const AugmentUnits& c) const { bus.publish(UnitsAugmentRequested{c.units, c.facility}); }
    };
    std::visit(Publish{bus_}, command);
}

std::vector<FactionId> RegistryAiWorld::ai_factions() const {
    std::set<FactionId> factions;
    registry_.each<AiCommander>(
        [&](core::EntityId id, AiCommander&) { factions.insert(owner_of(registry_, id)); });
    return {factions.begin(), factions.end()};
}

AiPersonality RegistryAiWorld::personality(FactionId faction) const {
    AiPersonality personality;
    registry_.each<AiCommander>([&](core::EntityId id, AiCommander& commander) {
        if (owner_of(registry_, id) != faction) {
            return;
        }
        personality.aggressiveness = commander.aggressiveness;
        personality.conservativeness = commander.conservativeness;
    });
    return personality;
}

std::optional<TileCoord> RegistryAiWorld::home_of(FactionId faction) const {
    const core::EntityId headquarters = find_headquarters(registry_, faction);
    if (headquarters == 0) {
        return std::nullopt;
    }
    return building_centre(*registry_.get<Building>(headquarters));
}

int RegistryAiWorld::built_count(FactionId faction, BuildingType type, std::optional<TileType> ore) const {
    int count = 0;
    for (const core::Entity& entity : registry_.entities()) {
        const Building* building = registry_.get<Building>(entity.id);
        if (building == nullptr || building->type != type || owner_of(registry_, entity.id) != faction) {
            continue;
        }
        if (!ore || terrain_.tile_at(building->tile) == *ore) {
            ++count;
        }
    }
    return count;
}

bool RegistryAiWorld::has_construction_site(FactionId faction) const {
    for (const core::Entity& entity : registry_.entities()) {
        if (registry_.has<ConstructionSite>(entity.id) && owner_of(registry_, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

bool RegistryAiWorld::has_producer(FactionId faction) const {
    for (const core::Entity& entity : registry_.entities()) {
        if (registry_.has<Producer>(entity.id) && !registry_.has<ConstructionSite>(entity.id) &&
            owner_of(registry_, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

bool RegistryAiWorld::is_buildable(BuildingType type) const {
    return find_construction(type) != nullptr;
}

core::EntityId RegistryAiWorld::payer_for(FactionId faction, BuildingType type) const {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return 0;
    }
    return ai_payer(registry_, faction, construction->cost);
}

std::optional<Item> RegistryAiWorld::lacking_cost(FactionId faction, BuildingType type) const {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return std::nullopt;
    }
    for (const ItemStack& stack : construction->cost) {
        int held = 0;
        for (const core::Entity& entity : registry_.entities()) {
            const SolidInventory* inventory = registry_.get<SolidInventory>(entity.id);
            if (inventory != nullptr && ai_pays_from(registry_, faction, entity.id)) {
                held += inventory->count(stack.item);
            }
        }
        if (held < stack.count) {
            return stack.item;
        }
    }
    return std::nullopt;
}

core::EntityId RegistryAiWorld::gather_cost(FactionId faction, BuildingType type) {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return 0;
    }
    return ai_gather_cost(registry_, faction, construction->cost);
}

namespace {

struct PowerBalance {
    float supply_kw = 0.0f;
    float demand_kw = 0.0f;          // every consumer, a site included: its power is reserved
    float finished_demand_kw = 0.0f; // only the finished ones
};

// What a faction's generators give and its consumers draw. A fuelled generator only counts
// while it runs: one without fuel gives nothing.
PowerBalance power_balance(const core::Registry& registry, FactionId faction) {
    PowerBalance balance;
    for (const core::Entity& entity : registry.entities()) {
        if (owner_of(registry, entity.id) != faction) {
            continue;
        }
        const auto* generator = registry.get<Generator>(entity.id);
        const bool gives = generator != nullptr && !registry.has<ConstructionSite>(entity.id) &&
                           (!generator->spec.input || generator->running);
        if (gives) {
            balance.supply_kw += generator->spec.power_kw;
        }
        if (const auto* drain = registry.get<PowerConsumer>(entity.id)) {
            balance.demand_kw += drain->demand_kw;
            balance.finished_demand_kw += registry.has<ConstructionSite>(entity.id) ? 0.0f : drain->demand_kw;
        }
    }
    return balance;
}

} // namespace

bool RegistryAiWorld::power_short(FactionId faction, BuildingType type, float margin) const {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return false;
    }
    const auto* consumer = construction->blueprint.find<PowerConsumer>();
    if (consumer == nullptr || consumer->demand_kw <= 0.0f) {
        return false;
    }
    const PowerBalance balance = power_balance(registry_, faction);
    return balance.demand_kw + consumer->demand_kw > balance.supply_kw * (1.0f - margin);
}

bool RegistryAiWorld::power_deficit(FactionId faction) const {
    const PowerBalance balance = power_balance(registry_, faction);
    return balance.finished_demand_kw > balance.supply_kw;
}

bool RegistryAiWorld::generator_starving(FactionId faction) const {
    for (const core::Entity& entity : registry_.entities()) {
        const auto* generator = registry_.get<Generator>(entity.id);
        if (generator != nullptr && generator->spec.input && !generator->running &&
            !registry_.has<ConstructionSite>(entity.id) && owner_of(registry_, entity.id) == faction) {
            return true;
        }
    }
    return false;
}

bool RegistryAiWorld::workers_short(FactionId faction, BuildingType type) const {
    const Construction* construction = find_construction(type);
    if (construction == nullptr) {
        return false;
    }
    const auto* staffing = construction->blueprint.find<Staffing>();
    if (staffing == nullptr || staffing->needed <= 0) {
        return false;
    }
    const AiWorkforce force = workforce(faction);
    return AiBuilderReserve + staffing->needed + force.jobs > force.workers;
}

AiWorkforce RegistryAiWorld::workforce(FactionId faction) const {
    AiWorkforce force;
    for (const core::Entity& entity : registry_.entities()) {
        if (owner_of(registry_, entity.id) != faction) {
            continue;
        }
        force.workers += registry_.has<Worker>(entity.id) ? 1 : 0;
        force.jobs += registry_.has<Hauler>(entity.id) ? 1 : 0;
        if (const auto* needs = registry_.get<Staffing>(entity.id)) {
            force.jobs += needs->needed;
        }
        const auto* housing = registry_.get<Housing>(entity.id);
        if (housing != nullptr && registry_.has<ConstructionSite>(entity.id)) {
            force.workers += housing->workers;
        }
    }
    return force;
}

int RegistryAiWorld::stock_of(FactionId faction, Item item) const {
    int count = 0;
    for (const core::Entity& entity : registry_.entities()) {
        const Building* building = registry_.get<Building>(entity.id);
        const SolidInventory* inventory = registry_.get<SolidInventory>(entity.id);
        if (building != nullptr && building->type == BuildingType::Storage && inventory != nullptr &&
            owner_of(registry_, entity.id) == faction) {
            count += inventory->count(item);
        }
    }
    return count;
}

RegistryAiWorld::SlotCount RegistryAiWorld::storage_slots(FactionId faction, std::optional<Item> item) const {
    SlotCount count;
    for (const core::Entity& entity : registry_.entities()) {
        const Building* storage = registry_.get<Building>(entity.id);
        const SolidInventory* inventory = registry_.get<SolidInventory>(entity.id);
        if (storage == nullptr || storage->type != BuildingType::Storage || inventory == nullptr ||
            owner_of(registry_, entity.id) != faction) {
            continue;
        }
        count.slots += inventory->capacity();
        for (const auto& slot : inventory->slots()) {
            count.taken += slot && (!item || slot->item.type == item->type) ? 1 : 0;
        }
    }
    return count;
}

std::optional<float> RegistryAiWorld::stock_fill(FactionId faction, Item item) const {
    const SlotCount count = storage_slots(faction, item);
    const auto share = static_cast<float>(static_cast<int>(static_cast<float>(count.slots) * AiStockShare));
    if (share <= 0.0f) {
        return std::nullopt;
    }
    return static_cast<float>(count.taken) / share;
}

std::optional<float> RegistryAiWorld::storage_fill(FactionId faction) const {
    const SlotCount count = storage_slots(faction, std::nullopt);
    if (count.slots == 0) {
        return std::nullopt;
    }
    return static_cast<float>(count.taken) / static_cast<float>(count.slots);
}

std::optional<TileCoord> RegistryAiWorld::building_tile(core::EntityId building) const {
    const Building* placed = registry_.get<Building>(building);
    if (placed == nullptr) {
        return std::nullopt;
    }
    return building_centre(*placed);
}

std::optional<int> RegistryAiWorld::supply_distance(FactionId faction, TileCoord tile) const {
    std::optional<int> nearest;
    registry_.each<Supply, Building>([&](core::EntityId id, Supply&, Building& supply) {
        if (owner_of(registry_, id) != faction || registry_.has<ConstructionSite>(id)) {
            return;
        }
        const TileCoord centre = building_centre(supply);
        const auto away = static_cast<int>(
            std::lround(std::hypot(static_cast<float>(tile.x - centre.x), static_cast<float>(tile.y - centre.y))));
        nearest = nearest ? std::min(*nearest, away) : away;
    });
    return nearest;
}

// The good `building` makes that ends up in the storages: a mine's ore, a factory's output.
std::optional<Item> RegistryAiWorld::product_of(core::EntityId building) const {
    const Producer* producer = registry_.get<Producer>(building);
    const Building* placed = registry_.get<Building>(building);
    if (producer == nullptr || placed == nullptr) {
        return std::nullopt;
    }
    if (producer->recipe.inputs.empty()) {
        return item_from_tile(terrain_.tile_at(placed->tile));
    }
    return producer->recipe.output;
}

std::optional<float> RegistryAiWorld::product_fill(FactionId faction, core::EntityId building) const {
    const std::optional<Item> product = product_of(building);
    if (!product || product->category != ItemCategory::Solid) {
        return std::nullopt;
    }
    return stock_fill(faction, *product);
}

int RegistryAiWorld::idle_workers(FactionId faction) const {
    return worker_report(registry_, faction).idle;
}

std::vector<WorkplaceEntry> RegistryAiWorld::workplaces(FactionId faction) const {
    return worker_report(registry_, faction).workplaces;
}

std::vector<LogisticEntry> RegistryAiWorld::routes(FactionId faction) const {
    return logistics_report(registry_, network_, faction);
}

bool RegistryAiWorld::is_factory(core::EntityId building) const {
    const Producer* producer = registry_.get<Producer>(building);
    return producer != nullptr && !producer->recipe.inputs.empty();
}

HaulMode RegistryAiWorld::haul_mode(core::EntityId destination) const {
    const Producer* producer = registry_.get<Producer>(destination);
    if (producer == nullptr) {
        return HaulMode::Put; // a supply or a fuelled generator only receives
    }
    return producer->recipe.inputs.empty() ? HaulMode::Take : HaulMode::Both;
}

bool RegistryAiWorld::feeds_generator(core::EntityId destination) const {
    const auto* generator = registry_.get<Generator>(destination);
    return generator != nullptr && generator->spec.input.has_value();
}

std::optional<Item> RegistryAiWorld::mine_ore(core::EntityId building) const {
    const Building* placed = registry_.get<Building>(building);
    const Producer* producer = registry_.get<Producer>(building);
    if (placed == nullptr || producer == nullptr || !producer->recipe.inputs.empty()) {
        return std::nullopt;
    }
    return item_from_tile(terrain_.tile_at(placed->tile));
}

// Whether no building stands on the ring of tiles around a footprint of `size` on `origin`:
// what the AI builds keeps a walkway all round, so it never boxes anything in.
bool RegistryAiWorld::has_walkway(TileCoord origin, TileSize size) const {
    for (int y = origin.y - 1; y <= origin.y + size.height; ++y) {
        for (int x = origin.x - 1; x <= origin.x + size.width; ++x) {
            const bool ring = x == origin.x - 1 || x == origin.x + size.width || y == origin.y - 1 ||
                              y == origin.y + size.height;
            if (ring && building_at(registry_, {x, y}) != 0) {
                return false;
            }
        }
    }
    return true;
}

// The free spot nearest the faction's front (its attack target) that brings supply at least
// AiOutpostMinGain tiles closer to it; none without a target or a worthwhile spot.
std::vector<TileCoord> RegistryAiWorld::outpost_sites(FactionId faction, const Construction& construction) const {
    const std::optional<TileCoord> front = building_tile(attack_target(faction, 0));
    if (!front) {
        return {};
    }
    const SiteFilter accept = [&](TileCoord tile) { return has_walkway(tile, construction.size); };
    const std::optional<TileCoord> site =
        nearest_site(registry_, terrain_, construction, faction, *front, AiOutpostSearchRadius, accept);
    if (!site) {
        return {};
    }
    const std::optional<int> reach = supply_distance(faction, *front);
    const auto gap = static_cast<int>(
        std::lround(std::hypot(static_cast<float>(site->x - front->x), static_cast<float>(site->y - front->y))));
    if (reach && gap > *reach - AiOutpostMinGain) {
        return {};
    }
    return {*site};
}

std::vector<TileCoord> RegistryAiWorld::candidate_sites(FactionId faction, BuildingType type,
                                                        std::optional<TileType> ore,
                                                        const std::vector<TileCoord>& cut_off,
                                                        const AiPersonality& personality) const {
    const Construction& construction = *find_construction(type);
    if (type == BuildingType::StorageOutpost) {
        return outpost_sites(faction, construction);
    }
    const TileCoord home = *home_of(faction);
    // A cut-off ore node is left out whole; near home only the very tile.
    const float cut_off_radius = ore ? static_cast<float>(AiUnreachableRadius) : 1.0f;
    const SiteFilter accept = [&](TileCoord tile) {
        if ((ore && terrain_.tile_at(tile) != *ore) || !has_walkway(tile, construction.size)) {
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
    if (!ore) {
        if (const auto site = nearest_site(registry_, terrain_, construction, faction, home, AiBuildRadius, accept)) {
            sites.push_back(*site);
        }
    }
    for (const OreNode& node : ore ? terrain_.nodes_near(home, static_cast<float>(AiClaimRadius))
                                   : std::vector<OreNode>{}) {
        if (node.type != *ore || static_cast<int>(sites.size()) >= AiSiteCandidates) {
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
        scores.push_back(site_score(context, site, personality));
    }
    std::vector<std::size_t> order(sites.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return scores[a] > scores[b]; });
    std::vector<TileCoord> ranked;
    for (const std::size_t index : order) {
        ranked.push_back(sites[index]);
    }
    return ranked;
}

bool RegistryAiWorld::can_walk_from_home(FactionId faction, TileCoord tile) const {
    return can_walk_to(registry_, terrain_, find_headquarters(registry_, faction), tile);
}

core::EntityId RegistryAiWorld::ore_blocker(FactionId faction, TileType ore) const {
    // The wanted site of a mine is the nearest node of its ore: when another faction's
    // territory holds the node's centre, that faction's building is what blocks it.
    const TileCoord home = *home_of(faction);
    for (const OreNode& node : terrain_.nodes_near(home, static_cast<float>(AiClaimRadius))) {
        if (node.type != ore) {
            continue;
        }
        const TileCoord centre{static_cast<int>(std::round(node.x)), static_cast<int>(std::round(node.y))};
        const core::EntityId blocker = blocking_building(registry_, faction, centre);
        // A blocker the faction has never seen is not known to block it.
        return fog_ == nullptr || blocker == 0 || fog_->knows(registry_, faction, blocker) ? blocker : 0;
    }
    return 0;
}

bool RegistryAiWorld::explored(FactionId faction, TileCoord tile) const {
    return fog_ == nullptr || fog_->visibility_at(faction, tile) != ChunkVisibility::Unknown;
}

std::optional<TileCoord> RegistryAiWorld::unexplored_tile(FactionId faction, TileCoord from,
                                                          const std::vector<TileCoord>& skip) const {
    if (fog_ == nullptr) {
        return std::nullopt;
    }
    return fog_->nearest_unknown(faction, from, skip, AiScoutRings);
}

AiSoldierCount RegistryAiWorld::soldier_count(FactionId faction) const {
    AiSoldierCount count;
    registry_.each<Soldier>([&](core::EntityId id, Soldier&) {
        if (owner_of(registry_, id) != faction) {
            return;
        }
        ++count.total;
        const auto* carried = registry_.get<SolidInventory>(id);
        const bool armed = carried != nullptr && carried->count(items::Weapon) > 0;
        count.unarmed += armed ? 0 : 1;
        count.dry += armed && carried->count(items::Ammo) == 0 ? 1 : 0;
    });
    return count;
}

std::vector<AiRecruiter> RegistryAiWorld::recruiters(FactionId faction) const {
    std::vector<AiRecruiter> found;
    registry_.each<Recruiter, SolidInventory>([&](core::EntityId id, Recruiter&, SolidInventory& stock) {
        if (owner_of(registry_, id) != faction || registry_.has<ConstructionSite>(id)) {
            return;
        }
        found.push_back({id, stock.count(items::Weapon), stock.count(items::Ammo)});
    });
    return found;
}

std::vector<core::EntityId> RegistryAiWorld::armed_soldiers(FactionId faction) const {
    return world::armed_soldiers(registry_, faction);
}

std::vector<AiAugmenter> RegistryAiWorld::augmenters(FactionId faction) const {
    std::vector<AiAugmenter> found;
    registry_.each<Augmenter, SolidInventory>([&](core::EntityId id, Augmenter&, SolidInventory& stock) {
        // A soldier sent to an unpowered facility would wait there with no end.
        if (owner_of(registry_, id) != faction || registry_.has<ConstructionSite>(id) ||
            !augmenter_powered(registry_, id)) {
            return;
        }
        AiAugmenter facility{id, {}, 0};
        for (int i = 0; i <= static_cast<int>(LastAugment); ++i) {
            if (can_afford_augment(stock, static_cast<Augment>(i))) {
                facility.affordable.push_back(static_cast<Augment>(i));
            }
        }
        found.push_back(std::move(facility));
    });
    registry_.each<AugmentOrder>([&](core::EntityId, AugmentOrder& order) {
        for (AiAugmenter& facility : found) {
            facility.incoming += facility.id == order.facility ? 1 : 0;
        }
    });
    return found;
}

std::vector<AiAugmentable> RegistryAiWorld::augmentable_soldiers(FactionId faction) const {
    std::vector<AiAugmentable> found;
    registry_.each<Soldier, PassiveSkills>([&](core::EntityId id, Soldier&, PassiveSkills& skills) {
        if (owner_of(registry_, id) != faction || !takes_orders(registry_, id) || registry_.has<PathFollower>(id) ||
            registry_.has<AttackOrder>(id) || registry_.has<ResupplyOrder>(id) ||
            registry_.has<AugmentOrder>(id)) {
            return;
        }
        if (const auto next = next_augment(skills)) {
            found.push_back({id, *next});
        }
    });
    return found;
}

core::EntityId RegistryAiWorld::attack_target(FactionId faction, core::EntityId preferred) const {
    return choose_target(registry_, faction, *home_of(faction), preferred, fog_);
}

core::EntityId RegistryAiWorld::attack_order_of(core::EntityId soldier) const {
    const auto* order = registry_.get<AttackOrder>(soldier);
    return order == nullptr ? 0 : order->target;
}

std::vector<core::EntityId> RegistryAiWorld::idle_far_from_home(
    FactionId faction, const std::vector<core::EntityId>& soldiers) const {
    const TileCoord home = *home_of(faction);
    std::vector<core::EntityId> far;
    for (const core::EntityId soldier : soldiers) {
        const auto* position = registry_.get<Position>(soldier);
        if (position == nullptr || registry_.has<PathFollower>(soldier) || registry_.has<ResupplyOrder>(soldier) ||
            registry_.has<AugmentOrder>(soldier)) {
            continue;
        }
        const TileCoord at = tile_containing(position->point);
        const float away = std::hypot(static_cast<float>(at.x - home.x), static_cast<float>(at.y - home.y));
        if (away > static_cast<float>(AiRallyRadius)) {
            far.push_back(soldier);
        }
    }
    return far;
}

} // namespace world
