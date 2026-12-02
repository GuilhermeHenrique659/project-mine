#include "scene/world/core/hauling.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

// Moves what fits of the stack in `source`'s slot `index` into `carrier`.
void take_slot(SolidInventory& carrier, SolidInventory& source, std::size_t index) {
    const ItemStack stack = *source.slots()[index];
    const int taken = stack.count - carrier.add(stack.item, stack.count);
    source.remove(stack.item, taken);
}

bool loadable(const SolidInventory& source, std::size_t index, const SolidInventory& destination) {
    const auto& slot = source.slots()[index];
    return slot && !source.filter(index) && wants(destination, slot->item);
}

} // namespace

void follow(core::Registry& registry, core::EntityId id, RouteFollower follower) {
    if (auto* existing = registry.get<RouteFollower>(id)) {
        *existing = follower;
        return;
    }
    registry.add(id, follower);
}

bool wants(const SolidInventory& destination, Item item) {
    bool has_sections = false;
    bool is_input = false;
    for (std::size_t i = 0; i < destination.capacity(); ++i) {
        const auto filter = destination.filter(i);
        has_sections = has_sections || filter.has_value();
        is_input = is_input || filter == item.type;
    }
    if (!has_sections) {
        return true;
    }
    SolidInventory probe = destination;
    return is_input && probe.add(item, 1) == 0;
}

void load(SolidInventory& carrier, SolidInventory& source, const SolidInventory& destination) {
    if (!carrier.is_empty()) {
        return;
    }
    for (std::size_t i = 0; i < source.slots().size(); ++i) {
        if (!loadable(source, i, destination)) {
            continue;
        }
        take_slot(carrier, source, i);
        return;
    }
}

void load_all(SolidInventory& carrier, SolidInventory& source, const SolidInventory& destination) {
    // What is already loaded counts against the destination's room.
    SolidInventory room = destination;
    for (const auto& slot : carrier.slots()) {
        if (slot) {
            room.add(slot->item, slot->count);
        }
    }
    for (std::size_t i = 0; i < source.slots().size(); ++i) {
        if (!loadable(source, i, room)) {
            continue;
        }
        const ItemStack stack = *source.slots()[i];
        const int fits = stack.count - room.add(stack.item, stack.count);
        const int taken = fits - carrier.add(stack.item, fits);
        source.remove(stack.item, taken);
    }
}

void unload(SolidInventory& carrier, SolidInventory& destination) {
    for (const auto& slot : carrier.slots()) {
        if (!slot) {
            continue;
        }
        const ItemStack stack = *slot;
        const int moved = stack.count - destination.add(stack.item, stack.count);
        carrier.remove(stack.item, moved);
    }
}

namespace {

bool made_by(const Recipe* recipe, ItemType type) {
    if (recipe == nullptr) {
        return false;
    }
    if (recipe->output && recipe->output->type == type) {
        return true;
    }
    return std::ranges::any_of(recipe->byproducts,
                               [&](const ItemStack& made) { return made.item.type == type; });
}

bool used_by(const Recipe& recipe, ItemType type) {
    return std::ranges::any_of(recipe.inputs,
                               [&](const ItemStack& input) { return input.item.type == type; });
}

} // namespace

void load_liquid(LiquidInventory& carrier, LiquidInventory& source,
                 const LiquidInventory& destination, const Recipe* source_recipe,
                 const Recipe* destination_recipe) {
    for (const Tank& tank : source.tanks()) {
        if (!tank.liquid || tank.amount == 0) {
            continue;
        }
        const Item liquid = *tank.liquid;
        // Filtered tanks hold the source's inputs, which stay, or its outputs, which go.
        if (tank.filter && !made_by(source_recipe, liquid.type)) {
            continue;
        }
        // A producer takes only its inputs; a storage takes anything.
        if (destination_recipe != nullptr && !used_by(*destination_recipe, liquid.type)) {
            continue;
        }
        LiquidInventory room = destination;
        const int fits = tank.amount - room.add(liquid, tank.amount);
        const int moved = fits - carrier.add(liquid, fits);
        if (moved == 0) {
            continue;
        }
        source.remove(liquid, moved);
        return;
    }
}

void unload_liquid(LiquidInventory& carrier, LiquidInventory& destination) {
    for (const ItemType type : carrier.liquids()) {
        const Item liquid = item_of(type);
        const int held = carrier.count(liquid);
        const int moved = held - destination.add(liquid, held);
        carrier.remove(liquid, moved);
    }
}

void send_worker_home(core::Registry& registry, core::EntityId worker, core::EntityId storage) {
    if (Worker* state = registry.get<Worker>(worker)) {
        state->state = WorkerState::Idle;
        state->workplace = 0;
    }
    const core::EntityId headquarters = find_headquarters(registry, owner_of(registry, worker));
    if (headquarters == 0 || !registry.has<Building>(storage)) {
        registry.remove<RouteFollower>(worker);
        return;
    }
    // Backwards along headquarters -> storage, joined where it stands: home.
    RouteFollower home{RouteKey{headquarters, storage}};
    home.forward = false;
    follow(registry, worker, home);
}

} // namespace world
