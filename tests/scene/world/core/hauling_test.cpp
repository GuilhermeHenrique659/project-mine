#include <gtest/gtest.h>

#include "scene/world/core/hauling.hpp"
#include "scene/world/core/items/item.hpp"

namespace items = world::items;
using world::ItemType;
using world::LiquidInventory;
using world::Recipe;
using world::SolidInventory;

namespace {

// A refinery: oil in, fuel out, each in its own filtered tank.
Recipe refinery_recipe() {
    Recipe recipe;
    recipe.inputs.push_back({items::Oil, 10});
    recipe.output = items::Fuel;
    return recipe;
}

LiquidInventory refinery_tanks() {
    LiquidInventory tanks(0);
    tanks.append(1000, ItemType::Oil).append(1000, ItemType::Fuel);
    return tanks;
}

} // namespace

TEST(Hauling, LiquidTruckTakesTheRefineryOutputButLeavesItsInput) {
    // Given
    const Recipe recipe = refinery_recipe();
    LiquidInventory refinery = refinery_tanks();
    refinery.add(items::Oil, 300);
    refinery.add(items::Fuel, 500);
    LiquidInventory truck(3000);
    const LiquidInventory storage(5000);

    // When
    world::load_liquid(truck, refinery, storage, &recipe, nullptr);

    // Then
    EXPECT_EQ(truck.count(items::Fuel), 500);
    EXPECT_EQ(truck.count(items::Oil), 0);
    EXPECT_EQ(refinery.count(items::Oil), 300);
}

TEST(Hauling, LiquidTruckDoesNotDeliverToAProducerWhatItDoesNotUse) {
    // Given
    const Recipe recipe = refinery_recipe();
    LiquidInventory storage(5000);
    storage.add(items::Fuel, 800);
    LiquidInventory truck(3000);
    const LiquidInventory refinery = refinery_tanks();

    // When
    world::load_liquid(truck, storage, refinery, nullptr, &recipe);

    // Then
    EXPECT_TRUE(truck.is_empty());
    EXPECT_EQ(storage.count(items::Fuel), 800);
}

TEST(Hauling, LiquidTruckLoadsNoMoreThanTheDestinationHasRoomFor) {
    // Given
    const Recipe recipe = refinery_recipe();
    LiquidInventory storage(5000);
    storage.add(items::Oil, 4000);
    LiquidInventory truck(3000);
    LiquidInventory refinery = refinery_tanks();
    refinery.add(items::Oil, 800);

    // When
    world::load_liquid(truck, storage, refinery, nullptr, &recipe);

    // Then
    EXPECT_EQ(truck.count(items::Oil), 200);
    EXPECT_EQ(storage.count(items::Oil), 3800);
}

TEST(Hauling, TruckLoadsOnlyWhatTheDestinationInputHasRoomFor) {
    // Given
    SolidInventory storage(10);
    storage.add(items::IronOre, items::IronOre.max_stack * 5);
    SolidInventory factory(0);
    factory.append(1, ItemType::IronOre);
    SolidInventory truck(10);

    // When
    world::load_all(truck, storage, factory);

    // Then
    EXPECT_EQ(truck.count(items::IronOre), items::IronOre.max_stack);
    EXPECT_EQ(storage.count(items::IronOre), items::IronOre.max_stack * 4);
}
