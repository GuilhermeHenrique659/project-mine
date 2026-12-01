#include "scene/world/core/systems/item_production_system.hpp"

#include <vector>

namespace world {

std::optional<Item> ItemProductionSystem::output_of(const Building& building,
                                                    const Recipe& recipe) const {
    return recipe.output ? recipe.output : item_from_tile(terrain_.tile_at(building.tile));
}

bool ItemProductionSystem::has_output(const Building& building, const Recipe& recipe) const {
    return output_of(building, recipe).has_value();
}

IdleReason ItemProductionSystem::craft(core::EntityId, const Building& building,
                                       Inventory& inventory, const Recipe& recipe) {
    if (!has_inputs(inventory, recipe)) {
        return IdleReason::MissingInput;
    }
    std::vector<ItemStack> products{{*output_of(building, recipe), recipe.output_count}};
    products.insert(products.end(), recipe.byproducts.begin(), recipe.byproducts.end());
    for (const ItemStack& input : recipe.inputs) {
        inventory.remove(input.item, input.count);
    }
    std::vector<ItemStack> added;
    for (const ItemStack& product : products) {
        const int left = inventory.add(product.item, product.count);
        added.push_back({product.item, product.count - left});
        if (left == 0) {
            continue;
        }
        // No room: undo the products that fit and the inputs.
        for (const ItemStack& made : added) {
            inventory.remove(made.item, made.count);
        }
        for (const ItemStack& input : recipe.inputs) {
            inventory.add(input.item, input.count);
        }
        return IdleReason::OutputFull;
    }
    return IdleReason::None;
}

} // namespace world
