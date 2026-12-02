#pragma once

#include <string>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"

namespace world {

// One generator or consumer of the power network: its entity label, its power (generated
// or demanded) and whether it is active (a generator running, a consumer getting all its
// power).
struct PowerEntry {
    core::EntityId id = 0;
    std::string name;
    float kw = 0.0f;
    bool active = true;
};

// The state of one faction's power network as the PowerSystem left it in its last update.
// Only the faction's finished buildings (no ConstructionSite) are listed, in registry order.
struct PowerReport {
    std::vector<PowerEntry> generators;
    std::vector<PowerEntry> consumers;
    float produced_kw = 0.0f; // sum of the running generators
    float demand_kw = 0.0f;   // sum of every consumer

    // Demand above production: a brownout, every consumer works at share().
    bool overloaded() const { return demand_kw > produced_kw; }

    // The share of their demand the consumers get: 1 unless overloaded, else produced / demand.
    float share() const { return overloaded() ? produced_kw / demand_kw : 1.0f; }
};

PowerReport power_report(const core::Registry& registry, FactionId faction);

} // namespace world
