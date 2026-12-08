#include "sim/simulation.hpp"
#include "scene/world/core/events/dev_events.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <optional>

#include "event/event_bus.hpp"
#include "game/save_game.hpp"
#include "input/input_handler.hpp"
#include "input/input_map.hpp"
#include "input/keyboard.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/power_report.hpp"
#include "scene/world/world_model.hpp"

namespace sim {

namespace {

// A keyboard that never reports a key: nobody plays the simulated game.
struct IdleKeyboard : input::Keyboard {
    bool is_pressed(input::Key) const override { return false; }
    bool is_down(input::Key) const override { return false; }
    std::optional<char> next_char() override { return std::nullopt; }
};

} // namespace

std::vector<FactionSnapshot> snapshot_factions(const core::Registry& registry) {
    std::map<world::FactionId, FactionSnapshot> by_faction;
    for (const auto& entity : registry.entities()) {
        const world::FactionId faction = world::owner_of(registry, entity.id);
        if (faction == world::NoFaction) {
            continue;
        }
        FactionSnapshot& snapshot = by_faction[faction];
        snapshot.faction = faction;
        snapshot.workers += registry.has<world::Worker>(entity.id) ? 1 : 0;
        snapshot.soldiers += registry.has<world::Soldier>(entity.id) ? 1 : 0;
        if (const auto* building = registry.get<world::Building>(entity.id)) {
            const bool site = registry.has<world::ConstructionSite>(entity.id);
            (site ? snapshot.sites : snapshot.buildings) += 1;
            if (!site) {
                snapshot.built[building->type] += 1;
            }
        }
        if (const auto* inventory = registry.get<world::SolidInventory>(entity.id)) {
            snapshot.weapons += inventory->count(world::items::Weapon);
            const int ammo = inventory->count(world::items::Ammo);
            snapshot.ammo += ammo;
            snapshot.ammo_stock += registry.has<world::Building>(entity.id) ? ammo : 0;
            snapshot.steel += inventory->count(world::items::Steel);
            snapshot.electronics += inventory->count(world::items::Electronics);
            snapshot.tools += inventory->count(world::items::Tool);
        }
    }

    std::vector<FactionSnapshot> result;
    for (auto& [faction, snapshot] : by_faction) {
        const world::PowerReport power = world::power_report(registry, faction);
        snapshot.power_produced_kw = static_cast<int>(power.produced_kw);
        snapshot.power_demand_kw = static_cast<int>(power.demand_kw);
        result.push_back(snapshot);
    }
    return result;
}

void WarTracker::observe(const core::Registry& registry) {
    const auto count_losses = [&](std::map<core::EntityId, world::FactionId>& seen,
                                  std::map<world::FactionId, int>& lost) {
        for (auto it = seen.begin(); it != seen.end();) {
            if (registry.is_alive(it->first)) {
                ++it;
                continue;
            }
            ++lost[it->second];
            it = seen.erase(it);
        }
    };
    count_losses(soldiers_, soldiers_lost_);
    count_losses(buildings_, buildings_lost_);
    for (const auto& entity : registry.entities()) {
        const world::FactionId faction = world::owner_of(registry, entity.id);
        if (faction == world::NoFaction) {
            continue;
        }
        if (registry.has<world::Soldier>(entity.id)) {
            soldiers_.emplace(entity.id, faction);
        }
        if (registry.has<world::Building>(entity.id)) {
            buildings_.emplace(entity.id, faction);
        }
    }
}

std::vector<WarSnapshot> WarTracker::snapshot(const core::Registry& registry) const {
    std::map<world::FactionId, WarSnapshot> by_faction;
    std::map<world::FactionId, float> front_sum;
    for (const auto& [faction, lost] : soldiers_lost_) {
        by_faction[faction].soldiers_lost = lost;
    }
    for (const auto& [faction, lost] : buildings_lost_) {
        by_faction[faction].buildings_lost = lost;
    }
    for (const auto& [id, faction] : buildings_) {
        by_faction[faction];
    }
    for (const auto& entity : registry.entities()) {
        const world::FactionId faction = world::owner_of(registry, entity.id);
        if (faction == world::NoFaction) {
            continue;
        }
        if (registry.has<world::Vehicle>(entity.id)) {
            ++by_faction[faction].vehicles;
            by_faction[faction].vehicles_attacking += registry.has<world::AttackOrder>(entity.id) ? 1 : 0;
        }
        if (!registry.has<world::Soldier>(entity.id)) {
            continue;
        }
        WarSnapshot& war = by_faction[faction];
        ++war.soldiers;
        const auto* bag = registry.get<world::SolidInventory>(entity.id);
        const bool weapon = bag && bag->count(world::items::Weapon) > 0;
        const bool ammo = bag && bag->count(world::items::Ammo) > 0;
        (!weapon ? war.unarmed : ammo ? war.armed : war.out_of_ammo) += 1;
        war.resupplying += registry.has<world::ResupplyOrder>(entity.id) ? 1 : 0;
        if (!registry.has<world::AttackOrder>(entity.id)) {
            continue;
        }
        ++war.attacking;
        const auto* at = registry.get<world::Position>(entity.id);
        const auto* hq = registry.get<world::Position>(world::find_headquarters(registry, faction));
        if (at && hq) {
            front_sum[faction] += std::hypot(at->point.x - hq->point.x, at->point.y - hq->point.y);
        }
    }

    std::vector<WarSnapshot> result;
    for (auto& [faction, war] : by_faction) {
        war.faction = faction;
        war.has_headquarters = world::find_headquarters(registry, faction) != 0;
        war.front_distance = war.attacking > 0 ? front_sum[faction] / static_cast<float>(war.attacking) : 0.0f;
        result.push_back(war);
    }
    return result;
}

SimResult run_simulation(std::uint64_t seed, int minutes, int war_every,
                         std::optional<float> aggressiveness, std::optional<float> conservativeness) {
    event::EventBus bus;
    IdleKeyboard keyboard;
    const input::InputHandler input{keyboard, input::InputMap::world_defaults()};
    scene::world::WorldModel model(bus, input, game::SaveGame{"Sim", 0, seed});

    if (aggressiveness || conservativeness) {
        for (const world::AiTraits& traits : model.ai_traits()) {
            model.enqueue(world::DevAiPersonalityRequested{
                traits.faction, aggressiveness.value_or(traits.aggressiveness),
                conservativeness.value_or(traits.conservativeness)});
        }
    }

    SimResult result;
    result.seed = seed;
    result.minutes = minutes;
    const int seconds = minutes * 60;
    double total_ms = 0.0;
    WarTracker war;
    for (int second = 0; second < seconds; ++second) {
        const auto start = std::chrono::steady_clock::now();
        model.update(1.0f);
        const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
        total_ms += elapsed.count();
        result.worst_second_ms = std::max(result.worst_second_ms, elapsed.count());
        if (war_every <= 0) {
            continue;
        }
        war.observe(model.registry());
        const int minute = (second + 1) / 60;
        if ((second + 1) % 60 == 0 && (minute % war_every == 0 || minute == minutes)) {
            result.war.push_back({minute, war.snapshot(model.registry())});
        }
    }
    result.average_second_ms = seconds > 0 ? total_ms / seconds : 0.0;
    result.factions = snapshot_factions(model.registry());
    for (const world::AiTraits& traits : model.ai_traits()) {
        for (FactionSnapshot& snapshot : result.factions) {
            if (snapshot.faction == traits.faction) {
                snapshot.aggressiveness = traits.aggressiveness;
                snapshot.conservativeness = traits.conservativeness;
            }
        }
    }
    return result;
}

std::string format_result(const SimResult& result) {
    std::string text = std::format("seed {} | {} min | ms per simulated second: worst {:.2f}, avg {:.2f}\n",
                                   result.seed, result.minutes, result.worst_second_ms,
                                   result.average_second_ms);
    for (const FactionSnapshot& f : result.factions) {
        text += std::format("  faction {}: workers {} soldiers {} buildings {} sites {} power {}/{} kW weapons {} ammo {} (stock {} carried {})",
                            static_cast<int>(f.faction), f.workers, f.soldiers, f.buildings, f.sites,
                            f.power_produced_kw, f.power_demand_kw, f.weapons, f.ammo, f.ammo_stock, f.ammo - f.ammo_stock);
        if (f.aggressiveness >= 0.0f) {
            text += std::format(" a={:.2f} c={:.2f}", f.aggressiveness, f.conservativeness);
        }
        text += "\n";
        if (f.aggressiveness < 0.0f) {
            continue;
        }
        text += std::format("    steel {} electronics {} tools {} |", f.steel, f.electronics, f.tools);
        for (const auto& [type, count] : f.built) {
            text += std::format(" {} {}", world::building_type_key(type), count);
        }
        text += "\n";
    }
    for (const WarSample& sample : result.war) {
        for (const WarSnapshot& w : sample.factions) {
            text += std::format("  war {:>3}m f{}: soldiers {} (armed {} dry {} unarmed {}) attacking {} at {:.0f} tiles "
                                "resupplying {} vehicles {} ({} attacking) hq {} lost soldiers {} buildings {}\n",
                                sample.minute, static_cast<int>(w.faction), w.soldiers, w.armed, w.out_of_ammo,
                                w.unarmed, w.attacking, w.front_distance, w.resupplying, w.vehicles, w.vehicles_attacking, w.has_headquarters ? "yes" : "no",
                                w.soldiers_lost, w.buildings_lost);
        }
    }
    return text;
}

} // namespace sim
