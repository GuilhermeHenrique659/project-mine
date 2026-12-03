#include "scene/world/core/ai/ai_system.hpp"

#include <algorithm>

#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/api/registry_ai_world.hpp"

namespace world {

namespace {

bool same_step(const AiBuildStep& a, const AiBuildStep& b) {
    return a.type == b.type && a.ore == b.ore;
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
    : world_(std::make_unique<RegistryAiWorld>(registry, bus, terrain, network)), order_(std::move(order)) {}

AiSystem::~AiSystem() = default;

void AiSystem::update(float delta_time) {
    clock_ += delta_time;
    since_thought_ += delta_time;
    if (since_thought_ < AiThinkInterval) {
        return;
    }
    since_thought_ -= AiThinkInterval;
    world_->refresh();
    for (const FactionId faction : world_->ai_factions()) {
        think(faction);
    }
}

void AiSystem::think(FactionId faction) {
    const std::optional<TileCoord> home = world_->home_of(faction);
    if (!home) {
        return;
    }
    // Goods that nobody carries are no use: every route its first haulers, then the jobs,
    // then the long routes their extra haulers.
    // One budget for the whole decision: the idle workers, the builders' reserve aside.
    Workforce workforce{world_->idle_workers(faction) - AiBuilderReserve, {}};
    haul(faction, false, workforce);
    staff(faction, workforce);
    haul(faction, true, workforce);
    rebalance(faction, workforce);
    build(faction);
    recruit(faction);
    attack(faction, *home);
}

void AiSystem::staff(FactionId faction, Workforce& workforce) {
    AiWorld& world = *world_;
    // Factories first: they turn the mines' ore into what the base needs.
    std::vector<WorkplaceEntry> workplaces = world.workplaces(faction);
    std::stable_partition(workplaces.begin(), workplaces.end(),
                          [&](const WorkplaceEntry& workplace) { return world.is_factory(workplace.id); });
    for (const WorkplaceEntry& workplace : workplaces) {
        // A factory whose product fills its share of the storages: its workers come back, and
        // it stays empty until the stock has fallen well below it (mines: see haul()).
        if (world.is_factory(workplace.id)) {
            if (const auto fill = world.product_fill(faction, workplace.id)) {
                if (*fill >= 1.0f) {
                    if (workplace.assigned > 0) {
                        world.send(AssignWorkers{workplace.id, -workplace.assigned});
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
            world.send(AssignWorkers{workplace.id, sent});
            workforce.available -= sent;
        }
        if (world.is_factory(workplace.id)) {
            workforce.short_of_workers += short_by - std::max(sent, 0);
        }
    }
}

void AiSystem::rebalance(FactionId faction, Workforce& workforce) {
    AiWorld& world = *world_;
    int wanted = workforce.short_of_workers;
    if (wanted <= 0 || workforce.available > 0) {
        return;
    }
    // Extra haulers first (above a route's minimum), from the mines' routes before the others;
    // never a generator's: its coal is the base's power.
    std::vector<LogisticEntry> routes = world.routes(faction);
    std::stable_partition(routes.begin(), routes.end(), [&](const LogisticEntry& route) {
        return world.haul_mode(route.key.to) == HaulMode::Take;
    });
    for (const LogisticEntry& route : routes) {
        if (route.cargo != RouteCargo::Solid || world.feeds_generator(route.key.to)) {
            continue;
        }
        const int extra = std::min(route.haulers - AiHaulersPerRoute, wanted);
        if (extra > 0) {
            world.send(RequestHaulers{route.key, world.haul_mode(route.key.to), -extra});
            wanted -= extra;
        }
        if (wanted <= 0) {
            return;
        }
    }
    // Then the miners of an ore its storages already have plenty of.
    for (const WorkplaceEntry& workplace : world.workplaces(faction)) {
        if (wanted <= 0) {
            return;
        }
        if (workplace.assigned == 0) {
            continue;
        }
        const std::optional<Item> ore = world.mine_ore(workplace.id);
        if (!ore || world.stock_of(faction, *ore) < AiOreSurplus) {
            continue;
        }
        world.send(AssignWorkers{workplace.id, -workplace.assigned});
        wanted -= workplace.assigned;
    }
}

void AiSystem::recruit(FactionId faction) {
    AiWorld& world = *world_;
    const AiSoldierCount count = world.soldier_count(faction);
    int soldiers = count.total;
    int unarmed = count.unarmed;
    if (soldiers >= AiArmySize) {
        return;
    }
    // A recruit comes out empty-handed and fetches its weapon from a barracks of its own: only
    // while one holds a weapon for it beyond those the unarmed soldiers are waiting for.
    for (const AiRecruiter& barracks : world.recruiters(faction)) {
        if (soldiers >= AiArmySize || barracks.weapons <= unarmed) {
            continue;
        }
        world.send(Recruit{barracks.id});
        ++soldiers;
        ++unarmed;
    }
}

void AiSystem::haul(FactionId faction, bool extra, Workforce& workforce) {
    AiWorld& world = *world_;
    // The generators' routes first: without their coal the whole base slows down.
    std::vector<LogisticEntry> routes = world.routes(faction);
    std::stable_partition(routes.begin(), routes.end(), [&](const LogisticEntry& route) {
        return world.feeds_generator(route.key.to);
    });
    for (const LogisticEntry& route : routes) {
        if (route.cargo != RouteCargo::Solid || route.length == 0 || (extra && workforce.available <= 0)) {
            continue;
        }
        // An ore filling its share of the storages: its haulers come back (leaving room for
        // the other goods), and stay off until the stock has fallen well below it.
        if (const auto fill = world.haul_mode(route.key.to) == HaulMode::Take
                                  ? world.product_fill(faction, route.key.to)
                                  : std::nullopt) {
            if (*fill >= 1.0f) {
                if (!extra && route.haulers > 0) {
                    world.send(RequestHaulers{route.key, world.haul_mode(route.key.to), -route.haulers});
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
        world.send(RequestHaulers{route.key, world.haul_mode(route.key.to), sent});
        workforce.available -= sent;
        if (sent_before == workforce.haulers.end()) {
            workforce.haulers.emplace_back(route.key, already + sent);
        } else {
            sent_before->second = already + sent;
        }
    }
}

std::optional<TileCoord> AiSystem::best_site(FactionId faction, const AiBuildStep& step) {
    std::vector<TileCoord>& cut_off = cut_off_[faction];
    const std::vector<TileCoord> sites = world_->candidate_sites(faction, step.type, step.ore, cut_off, personality_);
    int tried = 0;
    for (const TileCoord site : sites) {
        if (tried++ >= AiSiteAttempts) {
            break;
        }
        if (world_->can_walk_from_home(faction, site)) {
            return site;
        }
        cut_off.push_back(site);
    }
    return std::nullopt;
}

void AiSystem::note_blocker(FactionId faction, TileType ore) {
    if (const core::EntityId blocker = world_->ore_blocker(faction, ore)) {
        blocker_[faction] = blocker;
    }
}

void AiSystem::attack(FactionId faction, TileCoord home) {
    AiWorld& world = *world_;
    const std::vector<core::EntityId> armed = world.armed_soldiers(faction);
    const std::vector<core::EntityId> group = attack_group(armed);
    const core::EntityId target = group.empty() ? 0 : world.attack_target(faction, blocker_[faction]);
    if (target != 0) {
        // Only those not already on it: an order given again would restart their walk.
        std::vector<core::EntityId> sent;
        for (const core::EntityId soldier : group) {
            if (world.attack_order_of(soldier) != target) {
                sent.push_back(soldier);
            }
        }
        if (!sent.empty()) {
            world.send(Attack{sent, target});
        }
        return;
    }
    // No target or no army: whoever stands far from home, idle, walks back to it.
    std::vector<core::EntityId> returning = world.idle_far_from_home(faction, armed);
    if (!returning.empty()) {
        world.send(Move{std::move(returning), home});
    }
}

void AiSystem::build(FactionId faction) {
    AiWorld& world = *world_;
    if (world.has_construction_site(faction)) {
        return;
    }
    const std::vector<AiBuildStep>& order = order_;
    for (std::size_t index = 0; index < order.size(); ++index) {
        const AiBuildStep& step = order[index];
        int wanted = 0;
        for (std::size_t before = 0; before <= index; ++before) {
            wanted += same_step(order[before], step) ? 1 : 0;
        }
        if (world.built_count(faction, step.type, step.ore) >= wanted) {
            continue;
        }
        const auto retry = retry_at_.find({faction, index});
        if (retry != retry_at_.end() && clock_ < retry->second) {
            // Looked for in vain not long ago: the next step meanwhile, once something earns.
            if (!world.has_producer(faction)) {
                return;
            }
            continue;
        }
        // Power and hands first: a building the faction could not feed or staff waits behind a
        // coal generator or a house.
        AiBuildStep chosen = step;
        if (world.power_short(faction, step.type, AiPowerMargin)) {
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
            continue;
        }
        const core::EntityId payer = world.payer_for(faction, chosen.type);
        if (payer == 0) {
            // Saving up for it: later steps wait their turn.
            return;
        }
        const auto site = best_site(faction, chosen);
        if (chosen.ore) {
            note_blocker(faction, *chosen.ore);
        }
        if (!site) {
            // Nowhere to put it (no such ore nearby): this one later. The next step meanwhile,
            // once something earns: before that, skipping ahead would spend the first mine's ore.
            retry_at_[{faction, index}] = clock_ + AiSiteRetryInterval;
            if (!world.has_producer(faction)) {
                return;
            }
            continue;
        }
        world.send(Build{chosen.type, *site, payer});
        return;
    }
}

} // namespace world
