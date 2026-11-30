#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "scene/world/core/components/inventory.hpp"

namespace world {

// One tank: up to `capacity` units of a single liquid at a time. A filtered tank only
// takes its `filter` liquid.
struct Tank {
    int capacity = 0;
    std::optional<ItemType> filter = std::nullopt;
    std::optional<Item> liquid = std::nullopt;
    int amount = 0;
};

// Tanks of liquid. The first is a general tank of `capacity` (0 = none in practice) that
// takes any one liquid at a time; append() adds filtered tanks. Like SolidInventory, a
// liquid that has filtered tanks here goes only to those. Solid items are refused, and a
// tank holding one liquid refuses any other until emptied.
class LiquidInventory final : public Inventory {
public:
    explicit LiquidInventory(int capacity);

    InventoryType type() const override { return InventoryType::Liquid; }
    int add(Item item, int count) override;
    int remove(Item item, int count) override;
    int count(Item item) const override;
    bool is_empty() const override;

    // Appends a tank of `capacity` that takes only `filter`. Returns *this to chain.
    LiquidInventory& append(int capacity, ItemType filter);

    // Total capacity of all tanks.
    int capacity() const;
    // The first liquid held; empty when every tank is empty.
    std::optional<ItemType> liquid() const;
    // Every liquid held, in tank order.
    std::vector<ItemType> liquids() const;

    const std::vector<Tank>& tanks() const { return tanks_; }
    // Puts exactly this liquid (or nothing) in tank `index`, e.g. to restore a save. An index
    // outside the tanks, or a liquid the tank does not take, is ignored; the amount is
    // capped by the tank's capacity.
    void set_tank(std::size_t index, std::optional<ItemStack> stack);

private:
    bool accepts(const Tank& tank, ItemType type) const;

    std::vector<Tank> tanks_;
};

} // namespace world
