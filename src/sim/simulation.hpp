#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/construction/building_type.hpp"

namespace sim {

// What one faction owns at a moment of a simulation. `buildings` are finished,
// `sites` are still under construction.
struct FactionSnapshot {
    world::FactionId faction = world::NoFaction;
    int workers = 0;
    int soldiers = 0;
    int augmented = 0; // soldiers holding at least one augment
    int buildings = 0;
    int sites = 0;
    int power_produced_kw = 0;
    int power_demand_kw = 0;
    int weapons = 0;
    int ammo = 0;       // everything the faction's inventories hold
    int ammo_stock = 0; // the part of it held in buildings (the rest is carried by units)
    // Finished buildings by type, and the stock of the intermediates (steel, electronics, tools).
    std::map<world::BuildingType, int> built;
    int steel = 0;
    int electronics = 0;
    int tools = 0;
    // The AI's character, 0..1; negative for a faction no AI plays.
    float aggressiveness = -1.0f;
    float conservativeness = -1.0f;
};

// One entry for every faction that owns at least one entity (NoFaction excluded), sorted by faction id.
std::vector<FactionSnapshot> snapshot_factions(const core::Registry& registry);

// How one faction's war is going at a moment: its soldiers (armed = a weapon and ammo,
// out_of_ammo = a weapon but no ammo, unarmed = no weapon), those under an attack order
// and walking to resupply, how far the attackers stand from its headquarters on average
// (tiles, 0 with no attacker), its vehicles (and those under an attack order), whether its
// headquarters still stands, and what it has lost since the start.
struct WarSnapshot {
    world::FactionId faction = world::NoFaction;
    int soldiers = 0;
    int armed = 0;
    int out_of_ammo = 0;
    int unarmed = 0;
    int attacking = 0;
    int resupplying = 0;
    float front_distance = 0.0f;
    int vehicles = 0;
    int vehicles_attacking = 0;
    bool has_headquarters = false;
    int soldiers_lost = 0;
    int buildings_lost = 0;
};

// Remembers every owned soldier and building it has seen; one seen before and gone at a
// later observe() is a loss of its faction (entity ids are never reused).
class WarTracker {
public:
    void observe(const core::Registry& registry);
    // One entry per faction it has seen (alive or not), sorted by faction id.
    std::vector<WarSnapshot> snapshot(const core::Registry& registry) const;

private:
    std::map<core::EntityId, world::FactionId> soldiers_;
    std::map<core::EntityId, world::FactionId> buildings_;
    std::map<world::FactionId, int> soldiers_lost_;
    std::map<world::FactionId, int> buildings_lost_;
};

// The war at one minute of a run.
struct WarSample {
    int minute = 0;
    std::vector<WarSnapshot> factions;
};

// The outcome of simulating a new game: the timings are per simulated second (one update(1.0f) call).
struct SimResult {
    std::uint64_t seed = 0;
    int minutes = 0;
    double worst_second_ms = 0.0;
    double average_second_ms = 0.0;
    std::vector<FactionSnapshot> factions;
    std::vector<WarSample> war; // every `war_every` minutes and at the end, when asked for
};

// Runs a new game of the seed for `minutes` simulated minutes, headless (no window, no input).
// With `war_every` > 0 it also samples the war every that many minutes.
// `aggressiveness` / `conservativeness`, when given, replace the seeded traits of every AI.
SimResult run_simulation(std::uint64_t seed, int minutes, int war_every = 0,
                         std::optional<float> aggressiveness = std::nullopt,
                         std::optional<float> conservativeness = std::nullopt);

// One header line (seed, minutes, ms per simulated second), one line per faction, then one
// war line per faction and sample.
std::string format_result(const SimResult& result);

} // namespace sim
