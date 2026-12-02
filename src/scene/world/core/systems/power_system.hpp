#pragma once

#include <map>

#include "core/registry.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Balances the power networks every frame, one per faction (see Owner): a faction's
// generators only feed its own consumers. Finished generators (Generator, no
// ConstructionSite) supply their power_kw; one with an input burns input.count items of
// it from its SolidInventory every 1 / rate seconds and supplies nothing while it lacks them.
// A faction's finished consumers (PowerConsumer, no ConstructionSite) all get the same share
// of their demand: all of it while the supply covers the total demand, supply / demand in a
// brownout (they work that much slower, so a dip recovers by itself). The registry must
// outlive it. Runs before the ProductionSystem.
class PowerSystem : public System {
public:
    explicit PowerSystem(core::Registry& registry);

    void update(float delta_time) override;

    // Power supplied and demanded in the faction's network during the last update, in kW.
    float supply_kw(FactionId faction) const { return balance(faction).supply_kw; }
    float demand_kw(FactionId faction) const { return balance(faction).demand_kw; }

private:
    struct Balance {
        float supply_kw = 0.0f;
        float demand_kw = 0.0f;
    };

    Balance balance(FactionId faction) const;

    core::Registry& registry_;
    std::map<FactionId, Balance> balances_;
};

} // namespace world
