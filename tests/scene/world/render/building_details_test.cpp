#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/render/building_details.hpp"

using Lines = std::vector<std::string>;

TEST(BuildingDetails, AWorkingMineShowsItsStateAndPowerConsumption) {
    // Given
    core::Registry registry;
    const core::EntityId mine = registry.create("Mine");
    world::make_building(registry, mine, *world::find_construction(world::BuildingType::Mine),
                         {1, 1});

    // When
    const Lines lines = scene::world::building_details(registry, mine);

    // Then
    EXPECT_EQ(lines, (Lines{"State: Working", "Power: 100 kW"}));
}

TEST(BuildingDetails, ABrownedOutBuildingShowsTheShareOfPowerItGets) {
    // Given
    core::Registry registry;
    const core::EntityId mine = registry.create("Mine");
    world::make_building(registry, mine, *world::find_construction(world::BuildingType::Mine),
                         {1, 1});
    registry.get<world::PowerConsumer>(mine)->share = 0.75f;

    // When
    const Lines lines = scene::world::building_details(registry, mine);

    // Then
    EXPECT_EQ(lines, (Lines{"State: Working", "Power: 100 kW (75% power)"}));
}

TEST(BuildingDetails, AnIdleBuildingShowsWhyItIsIdle) {
    // Given
    core::Registry registry;
    const core::EntityId id = registry.create("Mine");
    const std::vector<std::pair<world::IdleReason, std::string>> cases{
        {world::IdleReason::NoPower, "State: Idle (no power)"},
        {world::IdleReason::NoResource, "State: Idle (no ore)"},
        {world::IdleReason::MissingInput, "State: Idle (missing input)"},
        {world::IdleReason::OutputFull, "State: Idle (output full)"},
    };

    for (const auto& [reason, expected] : cases) {
        // When
        registry.add(id, world::BuildingStatus{world::BuildingState::Idle, reason});
        const Lines lines = scene::world::building_details(registry, id);

        // Then
        EXPECT_EQ(lines, (Lines{expected}));
    }
}

TEST(BuildingDetails, AGeneratorShowsThePowerItGenerates) {
    // Given
    core::Registry registry;
    const core::EntityId hq = registry.create("Headquarters");
    world::make_building(registry, hq,
                         *world::find_construction(world::BuildingType::Headquarters), {0, 0});

    // When
    const Lines lines = scene::world::building_details(registry, hq);

    // Then
    EXPECT_EQ(lines, (Lines{"Generates: 1000 kW"}));
}

TEST(BuildingDetails, ABuildingWithoutStatusOrPowerHasNoDetails) {
    // Given
    core::Registry registry;
    const core::EntityId id = registry.create("Storage");
    registry.add(id, world::Building{});

    // When
    const Lines lines = scene::world::building_details(registry, id);

    // Then
    EXPECT_TRUE(lines.empty());
}

TEST(BuildingDetails, AVehicleShowsItsFuel) {
    // Given: a tank of 300 with 120 burned
    core::Registry registry;
    const core::EntityId tank = registry.create("Tank");
    registry.add(tank, world::FuelTank{300, 0.5f});
    registry.get<world::FuelTank>(tank)->tank.remove(world::items::Fuel, 120);

    // When
    const Lines lines = scene::world::building_details(registry, tank);

    // Then
    EXPECT_EQ(lines, (Lines{"Fuel: 180 / 300"}));
}

TEST(BuildingDetails, ALiquidInventoryShowsEachTanksLiquidAndAmount) {
    // Given: a general tank holding oil, an empty fuel tank and an unused general tank of 0
    core::Registry registry;
    const core::EntityId refinery = registry.create("Refinery");
    world::LiquidInventory tanks{1000};
    tanks.append(500, world::ItemType::Fuel);
    tanks.add(world::items::Oil, 400);
    registry.add(refinery, std::move(tanks));
    const core::EntityId truck = registry.create("Truck");
    world::LiquidInventory empty{3000};
    registry.add(truck, std::move(empty));

    // When
    const Lines refinery_lines = scene::world::building_details(registry, refinery);
    const Lines truck_lines = scene::world::building_details(registry, truck);

    // Then
    EXPECT_EQ(refinery_lines, (Lines{"Oil: 400 / 1000", "Fuel: 0 / 500"}));
    EXPECT_EQ(truck_lines, (Lines{"Liquid: 0 / 3000"}));
}
