#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"

namespace sim {

// What one faction owns at a moment of a simulation. `buildings` are finished,
// `sites` are still under construction.
struct FactionSnapshot {
    world::FactionId faction = world::NoFaction;
    int workers = 0;
    int soldiers = 0;
    int buildings = 0;
    int sites = 0;
    int power_produced_kw = 0;
    int power_demand_kw = 0;
    int weapons = 0;
    int ammo = 0;
};

// One entry for every faction that owns at least one entity (NoFaction excluded), sorted by faction id.
std::vector<FactionSnapshot> snapshot_factions(const core::Registry& registry);

// The outcome of simulating a new game: the timings are per simulated second (one update(1.0f) call).
struct SimResult {
    std::uint64_t seed = 0;
    int minutes = 0;
    double worst_second_ms = 0.0;
    double average_second_ms = 0.0;
    std::vector<FactionSnapshot> factions;
};

// Runs a new game of the seed for `minutes` simulated minutes, headless (no window, no input).
SimResult run_simulation(std::uint64_t seed, int minutes);

// One header line (seed, minutes, ms per simulated second) and one line per faction.
std::string format_result(const SimResult& result);

} // namespace sim
