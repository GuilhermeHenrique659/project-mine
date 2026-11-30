#include "scene/world/core/components/liquid_inventory.hpp"

#include <algorithm>

namespace world {

LiquidInventory::LiquidInventory(int capacity) {
    tanks_.push_back(Tank{std::max(0, capacity)});
}

LiquidInventory& LiquidInventory::append(int capacity, ItemType filter) {
    tanks_.push_back(Tank{std::max(0, capacity), filter});
    return *this;
}

bool LiquidInventory::accepts(const Tank& tank, ItemType type) const {
    if (tank.filter) return *tank.filter == type;
    return std::none_of(tanks_.begin(), tanks_.end(),
                        [&](const Tank& other) { return other.filter == type; });
}

int LiquidInventory::add(Item item, int count) {
    if (count <= 0) return 0;
    if (item.category != ItemCategory::Liquid) return count;

    int left = count;
    for (Tank& tank : tanks_) {
        if (left == 0) break;
        if (!accepts(tank, item.type)) continue;
        if (tank.liquid && tank.liquid->type != item.type) continue;
        const int added = std::min(left, tank.capacity - tank.amount);
        if (added <= 0) continue;
        tank.liquid = item;
        tank.amount += added;
        left -= added;
    }
    return left;
}

int LiquidInventory::remove(Item item, int count) {
    int removed = 0;
    for (auto tank = tanks_.rbegin(); tank != tanks_.rend() && removed < count; ++tank) {
        if (!tank->liquid || tank->liquid->type != item.type) continue;
        const int taken = std::min(count - removed, tank->amount);
        tank->amount -= taken;
        removed += taken;
        if (tank->amount == 0) tank->liquid.reset();
    }
    return removed;
}

int LiquidInventory::count(Item item) const {
    int total = 0;
    for (const Tank& tank : tanks_) {
        if (tank.liquid && tank.liquid->type == item.type) total += tank.amount;
    }
    return total;
}

bool LiquidInventory::is_empty() const {
    return std::all_of(tanks_.begin(), tanks_.end(), [](const Tank& tank) { return tank.amount == 0; });
}

int LiquidInventory::capacity() const {
    int total = 0;
    for (const Tank& tank : tanks_) total += tank.capacity;
    return total;
}

std::optional<ItemType> LiquidInventory::liquid() const {
    for (const Tank& tank : tanks_) {
        if (tank.liquid) return tank.liquid->type;
    }
    return std::nullopt;
}

std::vector<ItemType> LiquidInventory::liquids() const {
    std::vector<ItemType> held;
    for (const Tank& tank : tanks_) {
        if (tank.liquid && std::find(held.begin(), held.end(), tank.liquid->type) == held.end()) {
            held.push_back(tank.liquid->type);
        }
    }
    return held;
}

void LiquidInventory::set_tank(std::size_t index, std::optional<ItemStack> stack) {
    if (index >= tanks_.size()) return;
    Tank& tank = tanks_[index];
    if (!stack || stack->count <= 0) {
        tank.liquid.reset();
        tank.amount = 0;
        return;
    }
    if (stack->item.category != ItemCategory::Liquid || !accepts(tank, stack->item.type)) return;
    tank.liquid = stack->item;
    tank.amount = std::min(stack->count, tank.capacity);
}

} // namespace world
