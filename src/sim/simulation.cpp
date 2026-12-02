#include "sim/simulation.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <optional>

#include "event/event_bus.hpp"
#include "game/save_game.hpp"
#include "input/input_handler.hpp"
#include "input/input_map.hpp"
#include "input/keyboard.hpp"
#include "scene/world/core/components/building.hpp"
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
        if (registry.has<world::Building>(entity.id)) {
            (registry.has<world::ConstructionSite>(entity.id) ? snapshot.sites : snapshot.buildings) += 1;
        }
        if (const auto* inventory = registry.get<world::SolidInventory>(entity.id)) {
            snapshot.weapons += inventory->count(world::items::Weapon);
            snapshot.ammo += inventory->count(world::items::Ammo);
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

SimResult run_simulation(std::uint64_t seed, int minutes) {
    event::EventBus bus;
    IdleKeyboard keyboard;
    const input::InputHandler input{keyboard, input::InputMap::world_defaults()};
    scene::world::WorldModel model(bus, input, game::SaveGame{"Sim", 0, seed});

    SimResult result;
    result.seed = seed;
    result.minutes = minutes;
    const int seconds = minutes * 60;
    double total_ms = 0.0;
    for (int second = 0; second < seconds; ++second) {
        const auto start = std::chrono::steady_clock::now();
        model.update(1.0f);
        const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
        total_ms += elapsed.count();
        result.worst_second_ms = std::max(result.worst_second_ms, elapsed.count());
    }
    result.average_second_ms = seconds > 0 ? total_ms / seconds : 0.0;
    result.factions = snapshot_factions(model.registry());
    return result;
}

std::string format_result(const SimResult& result) {
    std::string text = std::format("seed {} | {} min | ms per simulated second: worst {:.2f}, avg {:.2f}\n",
                                   result.seed, result.minutes, result.worst_second_ms,
                                   result.average_second_ms);
    for (const FactionSnapshot& f : result.factions) {
        text += std::format("  faction {}: workers {} soldiers {} buildings {} sites {} power {}/{} kW weapons {} ammo {}\n",
                            static_cast<int>(f.faction), f.workers, f.soldiers, f.buildings, f.sites,
                            f.power_produced_kw, f.power_demand_kw, f.weapons, f.ammo);
    }
    return text;
}

} // namespace sim
