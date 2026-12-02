#include "scene/world/core/systems/power_system.hpp"

#include <algorithm>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

// Burns what a fuelled generator needs for dt and returns the share of it that was there.
float burn_fuel(Generator& generator, SolidInventory* inventory, float delta_time) {
    const ItemStack& input = *generator.spec.input;
    const float needed = generator.spec.rate * delta_time;
    if (needed <= 0.0f) {
        return 0.0f;
    }
    while (generator.fuel < needed && inventory != nullptr &&
           inventory->count(input.item) >= input.count) {
        inventory->remove(input.item, input.count);
        generator.fuel += 1.0f;
    }
    const float used = std::min(generator.fuel, needed);
    generator.fuel -= used;
    return used / needed;
}

void run_generator(Generator& generator, SolidInventory* inventory, float delta_time) {
    if (!generator.spec.input) {
        generator.efficiency = 1.0f;
    } else {
        const float supplied = burn_fuel(generator, inventory, delta_time);
        const float blend = std::min(1.0f, delta_time / FuelSmoothingTime);
        generator.efficiency += (supplied - generator.efficiency) * blend;
        if (generator.efficiency < 0.001f) {
            generator.efficiency = 0.0f;
        }
    }
    generator.output_kw = generator.spec.power_kw * generator.efficiency;
    generator.running = generator.output_kw > 0.0f;
}

} // namespace

PowerSystem::PowerSystem(core::Registry& registry) : registry_(registry) {}

PowerSystem::Balance PowerSystem::balance(FactionId faction) const {
    const auto found = balances_.find(faction);
    return found == balances_.end() ? Balance{} : found->second;
}

void PowerSystem::update(float delta_time) {
    balances_.clear();
    registry_.each<Generator>([&](core::EntityId id, Generator& generator) {
        if (registry_.has<ConstructionSite>(id)) {
            return;
        }
        run_generator(generator, registry_.get<SolidInventory>(id), delta_time);
        balances_[owner_of(registry_, id)].supply_kw += generator.output_kw;
    });
    registry_.each<PowerConsumer>([&](core::EntityId id, PowerConsumer& consumer) {
        if (!registry_.has<ConstructionSite>(id)) {
            balances_[owner_of(registry_, id)].demand_kw += consumer.demand_kw;
        }
    });
    registry_.each<PowerConsumer>([&](core::EntityId id, PowerConsumer& consumer) {
        const Balance network = balance(owner_of(registry_, id));
        consumer.share = network.demand_kw <= network.supply_kw
                             ? 1.0f
                             : network.supply_kw / network.demand_kw;
    });
}

} // namespace world
