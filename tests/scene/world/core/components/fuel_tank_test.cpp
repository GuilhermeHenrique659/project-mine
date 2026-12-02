#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"

namespace {

core::EntityId vehicle_with_fuel(core::Registry& registry, int amount) {
    const core::EntityId id = registry.create("truck");
    registry.add(id, world::FuelTank{200, 0.2f});
    registry.get<world::FuelTank>(id)->tank.remove(world::items::Diesel, 200 - amount);
    return id;
}

} // namespace

TEST(FuelTank, TakesOnlyDiesel) {
    // Given
    world::FuelTank fuel{100, 0.5f};
    fuel.tank.remove(world::items::Diesel, 100);

    // When
    const int oil_left = fuel.tank.add(world::items::Oil, 50);
    const int diesel_left = fuel.tank.add(world::items::Diesel, 30);

    // Then
    EXPECT_EQ(oil_left, 50);
    EXPECT_EQ(diesel_left, 0);
    EXPECT_EQ(fuel.amount(), 30);
}

TEST(FuelTank, BurningKeepsTheFractionSoASlowVehicleStillUsesFuel) {
    // Given: 0.5 diesel per tile
    world::FuelTank fuel{100, 0.5f};

    // When: ten drives of a tenth of a tile (0.5 diesel in all), then one more tile
    for (int i = 0; i < 10; ++i) {
        world::burn_fuel(fuel, 0.1f);
    }
    const int after_slow = fuel.amount();
    world::burn_fuel(fuel, 1.0f);

    // Then: nothing lost until a whole unit is burned, then 0.5 + 0.5 = 1 unit in all
    EXPECT_EQ(after_slow, 100);
    EXPECT_EQ(fuel.amount(), 99);
}

TEST(FuelTank, BurningNeverGoesBelowEmpty) {
    // Given
    world::FuelTank fuel{10, 1.0f};

    // When
    world::burn_fuel(fuel, 50.0f);

    // Then
    EXPECT_TRUE(fuel.empty());
    EXPECT_EQ(fuel.amount(), 0);
}

TEST(Refuel, MovesDieselUntilTheVehicleTankIsFull) {
    // Given: a truck 50 short of full and a source with plenty
    core::Registry registry;
    const core::EntityId truck = vehicle_with_fuel(registry, 150);
    world::LiquidInventory source{1000};
    source.add(world::items::Diesel, 500);

    // When
    const int moved = world::refuel(registry, truck, source);

    // Then
    EXPECT_EQ(moved, 50);
    EXPECT_EQ(registry.get<world::FuelTank>(truck)->amount(), 200);
    EXPECT_EQ(source.count(world::items::Diesel), 450);
}

TEST(Refuel, MovesWhatTheSourceHasWhenItIsNotEnough) {
    // Given
    core::Registry registry;
    const core::EntityId truck = vehicle_with_fuel(registry, 0);
    world::LiquidInventory source{1000};
    source.add(world::items::Diesel, 30);

    // When
    const int moved = world::refuel(registry, truck, source);

    // Then
    EXPECT_EQ(moved, 30);
    EXPECT_EQ(registry.get<world::FuelTank>(truck)->amount(), 30);
    EXPECT_TRUE(source.is_empty());
}

TEST(Refuel, IgnoresOtherLiquidsInTheSource) {
    // Given: a source holding only oil
    core::Registry registry;
    const core::EntityId truck = vehicle_with_fuel(registry, 0);
    world::LiquidInventory source{1000};
    source.add(world::items::Oil, 100);

    // When
    const int moved = world::refuel(registry, truck, source);

    // Then
    EXPECT_EQ(moved, 0);
    EXPECT_EQ(source.count(world::items::Oil), 100);
}

TEST(Refuel, AnEntityWithoutAFuelTankTakesNothing) {
    // Given
    core::Registry registry;
    const core::EntityId crate = registry.create("crate");
    world::LiquidInventory source{1000};
    source.add(world::items::Diesel, 100);

    // When
    const int moved = world::refuel(registry, crate, source);

    // Then
    EXPECT_EQ(moved, 0);
    EXPECT_EQ(source.count(world::items::Diesel), 100);
}
