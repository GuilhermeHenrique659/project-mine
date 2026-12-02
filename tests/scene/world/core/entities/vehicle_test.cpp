#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/selected.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/targeting.hpp"

namespace {

std::size_t passenger_count(const core::Registry& registry, core::EntityId vehicle) {
    return registry.get<world::Vehicle>(vehicle)->passengers.size();
}

} // namespace

TEST(Vehicle, ABattleTankSeatsSixAndRefusesTheSeventh) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    for (int i = 0; i < 6; ++i) {
        ASSERT_TRUE(world::board(registry, tank, world::spawn_soldier(registry, "S", {0.5f, 0.5f})));
    }
    const core::EntityId seventh = world::spawn_soldier(registry, "S", {0.5f, 0.5f});

    // When
    const bool boarded = world::board(registry, tank, seventh);

    // Then
    EXPECT_FALSE(boarded);
    EXPECT_EQ(passenger_count(registry, tank), world::BattleTankSeats);
    EXPECT_FALSE(registry.has<world::Passenger>(seventh));
}

TEST(Vehicle, BoardingSeatsThePassengerAndDropsItsSelection) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    registry.add(soldier, world::Selected{});

    // When
    world::board(registry, tank, soldier);

    // Then
    ASSERT_NE(registry.get<world::Passenger>(soldier), nullptr);
    EXPECT_EQ(registry.get<world::Passenger>(soldier)->vehicle, tank);
    EXPECT_TRUE(world::is_crewed(registry, tank));
    EXPECT_FALSE(registry.has<world::Selected>(soldier));
}

TEST(Vehicle, APassengerCannotBoardASecondVehicle) {
    // Given
    core::Registry registry;
    const core::EntityId first = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId second = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    world::board(registry, first, soldier);

    // When
    const bool boarded = world::board(registry, second, soldier);

    // Then
    EXPECT_FALSE(boarded);
    EXPECT_EQ(passenger_count(registry, second), 0u);
}

TEST(Vehicle, AVehicleCannotBoardAnotherVehicle) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId other = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});

    // When
    const bool boarded = world::board(registry, tank, other);

    // Then
    EXPECT_FALSE(boarded);
    EXPECT_EQ(passenger_count(registry, tank), 0u);
}

TEST(Vehicle, LeavingFreesTheSeatAndEmptiesTheCrew) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    world::board(registry, tank, soldier);

    // When
    world::leave(registry, soldier);

    // Then
    EXPECT_FALSE(registry.has<world::Passenger>(soldier));
    EXPECT_EQ(passenger_count(registry, tank), 0u);
    EXPECT_FALSE(world::is_crewed(registry, tank));
}

TEST(Vehicle, ATankCarryingThePlayerIsDrivenByThePlayer) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {0.5f, 0.5f});
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    const core::EntityId player = world::spawn_soldier(registry, "Player", {0.5f, 0.5f});
    registry.add(player, world::PlayerControlled{});
    world::board(registry, tank, soldier);
    ASSERT_FALSE(world::carries_player(registry, tank));

    // When
    world::board(registry, tank, player);

    // Then
    EXPECT_TRUE(world::carries_player(registry, tank));
}

TEST(Vehicle, ATankIsFoundOnTheTileItStandsOn) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {3.5f, 2.5f});
    world::spawn_soldier(registry, "Soldier", {1.5f, 1.5f});

    // When
    const core::EntityId on_tank = world::vehicle_at(registry, {3, 2});
    const core::EntityId on_soldier = world::vehicle_at(registry, {1, 1});

    // Then
    EXPECT_EQ(on_tank, tank);
    EXPECT_EQ(on_soldier, 0u);
}

TEST(Vehicle, TheNearestVehicleWithinReachIsFoundAndNoneBeyondIt) {
    // Given
    core::Registry registry;
    world::spawn_battle_tank(registry, "Far", {3.0f, 0.0f});
    const core::EntityId near = world::spawn_battle_tank(registry, "Near", {1.0f, 0.0f});
    world::spawn_soldier(registry, "Soldier", {0.5f, 0.0f});

    // When
    const core::EntityId within = world::nearest_vehicle(registry, {0.0f, 0.0f}, 2.0f, world::NoFaction);
    const core::EntityId beyond = world::nearest_vehicle(registry, {0.0f, 0.0f}, 0.5f, world::NoFaction);

    // Then
    EXPECT_EQ(within, near);
    EXPECT_EQ(beyond, 0u);
}

TEST(Vehicle, TheNearestVehicleSkipsACloserOneOfAnotherFaction) {
    // Given
    core::Registry registry;
    const core::EntityId own = world::spawn_battle_tank(registry, "Own", {1.5f, 0.0f});
    world::set_owner(registry, own, world::PlayerFaction);
    const core::EntityId rival = world::spawn_battle_tank(registry, "Rival", {1.0f, 0.0f});
    world::set_owner(registry, rival, world::FactionId{2});

    // When
    const core::EntityId found = world::nearest_vehicle(registry, {0.0f, 0.0f}, 2.0f, world::PlayerFaction);

    // Then
    EXPECT_EQ(found, own);
}

TEST(Vehicle, ASoldierInsideATankCannotBeTargetedButTheTankCan) {
    // Given
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {3.5f, 2.5f});
    world::board(registry, tank, world::spawn_soldier(registry, "Crew", {3.5f, 2.5f}));

    // When
    const core::EntityId target = world::shootable_at(registry, {3, 2}, 0);

    // Then
    EXPECT_EQ(target, tank);
}

TEST(Vehicle, ALiquidCargoTruckCarriesLiquidsButNoSolidCargo) {
    // Given
    core::Registry registry;
    const core::EntityId truck = world::spawn_liquid_cargo_truck(registry, "Truck", {0.5f, 0.5f});

    // When
    const auto* tanks = registry.get<world::LiquidInventory>(truck);
    ASSERT_NE(tanks, nullptr);
    const int fuel_left = registry.get<world::LiquidInventory>(truck)->add(world::items::Fuel, 100);
    const int steel_left = registry.get<world::SolidInventory>(truck)->add(world::items::Steel, 1);

    // Then
    EXPECT_EQ(fuel_left, 0);
    EXPECT_EQ(steel_left, 1);
}

TEST(VehicleFuel, EveryKindOfVehicleSpawnsWithAFullTank) {
    // Given
    core::Registry registry;

    // When
    const core::EntityId ids[] = {
        world::spawn_battle_tank(registry, "Tank", {1.5f, 1.5f}),
        world::spawn_mobile_artillery(registry, "Gun", {2.5f, 1.5f}),
        world::spawn_cargo_truck(registry, "Cargo", {3.5f, 1.5f}),
        world::spawn_liquid_cargo_truck(registry, "Tanker", {4.5f, 1.5f})};

    // Then
    for (const core::EntityId id : ids) {
        const auto* fuel = registry.get<world::FuelTank>(id);
        ASSERT_NE(fuel, nullptr);
        EXPECT_GT(fuel->capacity(), 0);
        EXPECT_EQ(fuel->amount(), fuel->capacity());
        EXPECT_GT(fuel->per_tile, 0.0f);
    }
}

TEST(VehicleFuel, ALiquidTruckKeepsItsFuelApartFromItsCargo) {
    // Given
    core::Registry registry;
    const core::EntityId truck = world::spawn_liquid_cargo_truck(registry, "Tanker", {1.5f, 1.5f});

    // When
    const auto* cargo = registry.get<world::LiquidInventory>(truck);

    // Then: the cargo tank is empty although the fuel tank is full
    ASSERT_NE(cargo, nullptr);
    EXPECT_TRUE(cargo->is_empty());
    EXPECT_FALSE(registry.get<world::FuelTank>(truck)->empty());
}

TEST(Vehicle, ATankIsFoundOnATileItsHullCoversBesideItsCentre) {
    // Given: a tank whose hull reaches a tile around its centre tile (3, 2)
    core::Registry registry;
    const core::EntityId tank = world::spawn_battle_tank(registry, "Tank", {3.5f, 2.5f});

    // When
    const core::EntityId beside = world::vehicle_at(registry, {4, 3});
    const core::EntityId beyond = world::vehicle_at(registry, {6, 2});

    // Then
    EXPECT_EQ(beside, tank);
    EXPECT_EQ(beyond, 0u);
}
