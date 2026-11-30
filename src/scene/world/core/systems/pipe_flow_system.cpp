#include "scene/world/core/systems/pipe_flow_system.hpp"

#include <algorithm>
#include <cmath>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/events/building_events.hpp"

namespace world {

namespace {

bool is_input(const Producer& producer, ItemType liquid) {
    const auto& inputs = producer.recipe.inputs;
    return std::any_of(inputs.begin(), inputs.end(),
                       [&](const ItemStack& input) { return input.item.type == liquid; });
}

// Moves one unit of `liquid` from `from` to `to` when `from` gives it out (not one of its
// own inputs) and `to` takes it in (anything for a storage, only its inputs for a producer).
bool move_liquid(core::Registry& registry, core::EntityId from, core::EntityId to, ItemType liquid) {
    if (from == to || is_input(*registry.get<Producer>(from), liquid)) {
        return false;
    }
    if (const Producer* consumer = registry.get<Producer>(to); consumer && !is_input(*consumer, liquid)) {
        return false;
    }
    LiquidInventory* source = registry.get<LiquidInventory>(from);
    LiquidInventory* target = registry.get<LiquidInventory>(to);
    if (source == nullptr || target == nullptr) {
        return false;
    }
    return transfer_items(*source, *target, item_of(liquid), 1) == 1;
}

// Moves one unit from one of the producers to one of the consumers, taking turns: starts
// with the pair after the last one that moved (`turn`). False when no pair can move one.
bool move_one(core::Registry& registry, const std::vector<core::EntityId>& producers,
              const std::vector<core::EntityId>& consumers, std::size_t& turn) {
    const std::size_t pairs = producers.size() * consumers.size();
    for (std::size_t tried = 0; tried < pairs; ++tried) {
        const std::size_t pair = (turn + tried) % pairs;
        const core::EntityId from = producers[pair % producers.size()];
        const core::EntityId to = consumers[pair / producers.size()];
        const LiquidInventory* source = registry.get<LiquidInventory>(from);
        if (source == nullptr) {
            continue;
        }
        for (const ItemType liquid : source->liquids()) {
            if (move_liquid(registry, from, to, liquid)) {
                turn = pair + 1;
                return true;
            }
        }
    }
    return false;
}

} // namespace

PipeFlowSystem::PipeFlowSystem(core::Registry& registry, event::EventBus& bus)
    : registry_(registry),
      placed_(event::subscribe_scoped<BuildingPlaced>(bus, [this](const BuildingPlaced&) { dirty_ = true; })),
      completed_(event::subscribe_scoped<BuildingCompleted>(
          bus, [this](const BuildingCompleted&) { dirty_ = true; })) {}

void PipeFlowSystem::update(float delta_time) {
    if (dirty_) {
        dirty_ = false;
        network_.rebuild(registry_);
        budgets_.assign(network_.groups().size(), 0.0f);
        turns_.assign(network_.groups().size(), 0);
    }
    for (std::size_t index = 0; index < network_.groups().size(); ++index) {
        const PipeGroup& group = network_.groups()[index];
        std::vector<core::EntityId> producers;
        std::vector<core::EntityId> consumers;
        for (const core::EntityId member : group.members) {
            if (registry_.has<Producer>(member)) {
                producers.push_back(member);
            }
            consumers.push_back(member);
        }
        if (producers.empty() || consumers.empty()) {
            continue;
        }
        float& budget = budgets_[index];
        budget += PipeThroughput * delta_time;
        const int units = static_cast<int>(std::floor(budget));
        budget -= static_cast<float>(units);
        for (int unit = 0; unit < units; ++unit) {
            if (!move_one(registry_, producers, consumers, turns_[index])) {
                // Nothing can move: do not bank the flow for later.
                budget = 0.0f;
                break;
            }
        }
    }
}

} // namespace world
