#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/route_truck.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/systems/character_move_system.hpp"
#include "scene/world/core/systems/move_order_system.hpp"
#include "scene/world/core/systems/path_follow_system.hpp"
#include "scene/world/core/systems/resupply_system.hpp"
#include "scene/world/core/systems/route_truck_system.hpp"
#include "scene/world/core/systems/vehicle_drive_system.hpp"
#include "scene/world/core/systems/vehicle_move_system.hpp"
#include "scene/world/core/systems/vehicle_system.hpp"
#include "scene/world/core/systems/worker_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr float Frame = 1.0f / 60.0f;
constexpr world::TileCoord StorageTile{6, 0};
constexpr world::TileCoord MineTile{14, 0};

// A headquarters at (0, 0), a storage at (6, 0) and a mine at (14, 0) (a solid route), or a
// liquid storage and an oil pump (a liquid route, see use_liquid_route), on grass, with every
// route computed, and the systems a truck needs, in the game's order.
struct Fixture {
    Fixture() {
        add(world::BuildingType::Headquarters, {0, 0}, 10);
        storage = add(world::BuildingType::Storage, StorageTile, 10);
        mine = add(world::BuildingType::Mine, MineTile, 10);
        registry.add(mine, world::Producer{});
        route = {storage, mine};
        network.rebuild(registry, terrain);
    }

    core::EntityId add(world::BuildingType type, world::TileCoord tile, std::size_t slots) {
        const core::EntityId id = registry.create("building");
        registry.add(id, world::Building{type, tile});
        registry.add(id, world::Position{{tile.x + 0.5f, tile.y + 0.5f}});
        registry.add(id, world::SolidInventory{slots});
        return id;
    }

    // Swaps the solid route for a liquid storage and an oil pump (a tank each).
    void use_liquid_route(int pump_oil) {
        for (const core::EntityId id : {storage, mine}) {
            registry.destroy(id);
        }
        storage = add(world::BuildingType::LiquidStorage, StorageTile, 0);
        mine = add(world::BuildingType::OilPump, MineTile, 0);
        registry.add(storage, world::LiquidInventory{5000});
        registry.add(mine, world::LiquidInventory{1000});
        liquid(mine).add(world::items::Oil, pump_oil);
        route = {storage, mine};
        network.rebuild(registry, terrain);
    }

    core::EntityId add_worker(world::WorldPoint at = {0.5f, 0.5f}) {
        return world::spawn_worker(registry, "Worker", at);
    }

    core::EntityId add_truck(world::WorldPoint at) {
        return world::spawn_cargo_truck(registry, "Cargo Truck", at);
    }

    // Puts a boarded driver in the truck and the truck on the route; returns the driver.
    core::EntityId add_driven(core::EntityId truck, world::TruckLeg leg, world::HaulMode mode,
                              std::uint64_t assigned = 1) {
        const core::EntityId driver = add_worker();
        registry.get<world::Worker>(driver)->state = world::WorkerState::Working;
        world::board(registry, truck, driver);
        registry.add(driver, world::TruckDriver{truck, storage});
        registry.add(truck, world::RouteTruck{route, mode, leg, driver, true, assigned});
        return driver;
    }

    world::SolidInventory& inventory(core::EntityId id) { return *registry.get<world::SolidInventory>(id); }
    world::LiquidInventory& liquid(core::EntityId id) { return *registry.get<world::LiquidInventory>(id); }
    const world::RouteTruck* assignment(core::EntityId truck) { return registry.get<world::RouteTruck>(truck); }

    void run(int frames) {
        for (int i = 0; i < frames; ++i) {
            workers.update(Frame);
            moves.update(Frame);
            resupply.update(Frame);
            paths.update(Frame);
            drive.update(Frame);
            walk.update(Frame);
            roll.update(Frame);
            vehicles.update(Frame);
            trucks.update(Frame);
        }
    }

    core::Registry registry;
    event::EventBus bus;
    world::Terrain terrain{7};
    world::EntityFactory factory = world::make_entity_factory();
    world::RouteNetwork network{world::default_route_planner()};
    world::WorkerSystem workers{registry, bus, factory, terrain};
    world::MoveOrderSystem moves{registry, bus, terrain};
    world::ResupplySystem resupply{registry, bus, terrain};
    world::PathFollowSystem paths{registry};
    world::VehicleDriveSystem drive{registry};
    world::CharacterMoveSystem walk{registry, bus};
    world::VehicleMoveSystem roll{registry};
    world::VehicleSystem vehicles{registry, bus, terrain};
    world::RouteTruckSystem trucks{registry, bus, network};
    core::EntityId storage = 0;
    core::EntityId mine = 0;
    world::RouteKey route;
};

} // namespace

TEST(RouteTruckSystem, AssigningPicksTheNearestFreeCargoTruckAndAnIdleWorkerBoardsIt) {
    // Given: a far and a near cargo truck, a liquid truck and a tank, and one idle worker
    Fixture f;
    const auto far_truck = f.add_truck({0.5f, 4.5f});
    const auto near_truck = f.add_truck({6.5f, 4.5f});
    const auto liquid_truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {6.5f, 3.5f});
    const auto tank = world::spawn_battle_tank(f.registry, "Tank", {6.5f, 2.5f});
    const auto worker = f.add_worker();

    // When
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Put, 1});

    // Then: the near cargo truck is on the route in the requested mode, its driver is the worker
    ASSERT_NE(f.assignment(near_truck), nullptr);
    EXPECT_EQ(f.assignment(near_truck)->route, f.route);
    EXPECT_EQ(f.assignment(near_truck)->mode, world::HaulMode::Put);
    EXPECT_EQ(f.assignment(near_truck)->driver, worker);
    EXPECT_EQ(f.registry.get<world::Worker>(worker)->state, world::WorkerState::Working);
    EXPECT_TRUE(f.registry.has<world::BoardOrder>(worker));
    for (const auto other : {far_truck, liquid_truck, tank}) {
        EXPECT_EQ(f.assignment(other), nullptr);
    }
}

TEST(RouteTruckSystem, ALiquidRouteRefusesACargoTruckButTakesALiquidOne) {
    // Given: a liquid route, a cargo truck and a liquid cargo truck, an idle worker
    Fixture f;
    f.use_liquid_route(0);
    const auto cargo = f.add_truck({6.5f, 4.5f});
    const auto liquid_truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {0.5f, 6.5f});
    f.add_worker();

    // When
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, 1});

    // Then
    EXPECT_EQ(f.assignment(cargo), nullptr);
    EXPECT_NE(f.assignment(liquid_truck), nullptr);
}

TEST(RouteTruckSystem, NothingHappensWithoutAnIdleWorkerOrWithoutAFreeTruck) {
    // Given: a truck but no worker
    Fixture f;
    const auto truck = f.add_truck({6.5f, 4.5f});

    // When
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, 1});

    // Then
    EXPECT_EQ(f.assignment(truck), nullptr);

    // When: two workers arrive and the request is made twice (one truck only)
    const auto first = f.add_worker();
    const auto second = f.add_worker();
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, 1});
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, 1});

    // Then: one worker drives it, the other stays idle
    ASSERT_NE(f.assignment(truck), nullptr);
    const auto idle = f.assignment(truck)->driver == first ? second : first;
    EXPECT_EQ(f.registry.get<world::Worker>(idle)->state, world::WorkerState::Idle);
}

TEST(RouteTruckSystem, ADriverBoardsThenTheTruckCarriesTheMinesOutputToTheStorage) {
    // Given: a mine holding ore and coal (the output), an idle worker and a cargo truck
    Fixture f;
    f.inventory(f.mine).add(world::items::IronOre, 5);
    f.inventory(f.mine).add(world::items::Coal, 4);
    const auto truck = f.add_truck({6.5f, 4.5f});
    const auto worker = f.add_worker({6.5f, 5.5f});
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, 1});

    // When: the driver boards and the truck makes its first round
    f.run(60 * 40);

    // Then: both stacks left the mine in one trip and sit in the storage; the driver stays at the wheel
    EXPECT_EQ(f.inventory(f.storage).count(world::items::IronOre), 5);
    EXPECT_EQ(f.inventory(f.storage).count(world::items::Coal), 4);
    EXPECT_EQ(f.inventory(f.mine).count(world::items::IronOre), 0);
    EXPECT_TRUE(f.inventory(truck).is_empty());
    EXPECT_EQ(f.registry.get<world::Worker>(worker)->state, world::WorkerState::Working);
    EXPECT_NE(f.registry.get<world::Passenger>(worker), nullptr);
}

TEST(RouteTruckSystem, InPutModeATruckLoadsOnlyWhatTheBuildingWantsFromTheStorage) {
    // Given: a mine whose input is Coal, a storage holding ore and coal, a truck at the storage
    Fixture f;
    f.inventory(f.mine) = world::SolidInventory{2}.append(1, world::ItemType::Coal);
    f.inventory(f.storage).add(world::items::IronOre, 8);
    f.inventory(f.storage).add(world::items::Coal, 6);
    const auto truck = f.add_truck({6.5f, 1.5f});
    f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Put);

    // When: it loads (6 items take 0.06 s) and leaves
    for (int i = 0; i < 6; ++i) {
        f.trucks.update(Frame);
    }

    // Then: it carries the coal only, and heads to the mine
    EXPECT_EQ(f.inventory(truck).count(world::items::Coal), 6);
    EXPECT_EQ(f.inventory(f.storage).count(world::items::IronOre), 8);
    EXPECT_EQ(f.assignment(truck)->leg, world::TruckLeg::ToDestination);
    EXPECT_TRUE(f.registry.has<world::PathFollower>(truck));
}

TEST(RouteTruckSystem, ALiquidTruckTakesAPumpsOilIntoTheStorage) {
    // Given: an oil pump holding oil, a liquid truck at the pump heading there
    Fixture f;
    f.use_liquid_route(400);
    const auto truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {14.5f, 1.5f});
    f.add_driven(truck, world::TruckLeg::ToDestination, world::HaulMode::Take);

    // When: it loads at the pump, then (put at the storage) unloads there
    f.trucks.update(Frame);
    const int carried = f.liquid(truck).count(world::items::Oil);
    for (int i = 0; i < 245; ++i) { // 400 units take 4 s to load
        f.trucks.update(Frame);
    }
    f.registry.get<world::Position>(truck)->point = {6.5f, 1.5f};
    f.registry.remove<world::PathFollower>(truck);
    f.trucks.update(Frame);

    // Then
    EXPECT_EQ(carried, 400);
    EXPECT_EQ(f.liquid(f.mine).count(world::items::Oil), 0);
    EXPECT_EQ(f.liquid(f.storage).count(world::items::Oil), 400);
    EXPECT_TRUE(f.liquid(truck).is_empty());
}

TEST(RouteTruckSystem, ATruckStaysAtTheStopForAsLongAsTheUnitsItMovedTakeToTransfer) {
    // Given: a liquid truck holding 400 oil at the storage, which takes it (4 s to unload)
    Fixture f;
    f.use_liquid_route(0);
    const auto truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {6.5f, 1.5f});
    f.liquid(truck).add(world::items::Oil, 400);
    f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);
    int approaches = 0;
    const auto subscription = event::subscribe_scoped<world::UnitsApproachRequested>(
        f.bus, [&](const world::UnitsApproachRequested&) { ++approaches; });

    // When: just under 4 s pass, then a little more
    for (int i = 0; i < 230; ++i) {
        f.trucks.update(Frame);
    }
    const int approaches_while_unloading = approaches;
    const auto leg_while_unloading = f.assignment(truck)->leg;
    for (int i = 0; i < 20; ++i) {
        f.trucks.update(Frame);
    }

    // Then: the goods moved at once, the truck stayed meanwhile, then left for the other end
    EXPECT_EQ(f.liquid(f.storage).count(world::items::Oil), 400);
    EXPECT_EQ(approaches_while_unloading, 0);
    EXPECT_EQ(leg_while_unloading, world::TruckLeg::ToStorage);
    EXPECT_EQ(approaches, 1);
    EXPECT_EQ(f.assignment(truck)->leg, world::TruckLeg::ToDestination);
}

TEST(RouteTruckSystem, ATruckWithNothingToMoveLeavesTheStopAtOnce) {
    // Given: an empty liquid truck at a storage holding nothing to send
    Fixture f;
    f.use_liquid_route(0);
    const auto truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {6.5f, 1.5f});
    f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);
    int approaches = 0;
    const auto subscription = event::subscribe_scoped<world::UnitsApproachRequested>(
        f.bus, [&](const world::UnitsApproachRequested&) { ++approaches; });

    // When
    f.trucks.update(Frame);

    // Then
    EXPECT_EQ(approaches, 1);
    EXPECT_EQ(f.assignment(truck)->leg, world::TruckLeg::ToDestination);
}

TEST(RouteTruckSystem, ALiquidTruckPutsOilOnlyInTheTankTheBuildingAccepts) {
    // Given: a building with an Oil input tank of 500, a truck holding 800 oil there
    Fixture f;
    f.use_liquid_route(0);
    f.liquid(f.mine) = world::LiquidInventory{1000}.append(500, world::ItemType::Oil);
    const auto truck = world::spawn_liquid_cargo_truck(f.registry, "Liquid", {14.5f, 1.5f});
    f.liquid(truck).add(world::items::Oil, 800);
    f.add_driven(truck, world::TruckLeg::ToDestination, world::HaulMode::Put);

    // When
    f.trucks.update(Frame);

    // Then: it unloads what the input tank fits and keeps the rest
    EXPECT_EQ(f.liquid(f.mine).count(world::items::Oil), 500);
    EXPECT_EQ(f.liquid(truck).count(world::items::Oil), 300);
}

TEST(RouteTruckSystem, ReleasingTakesTheMostRecentTruckOffTheRouteAndSendsItsDriverHome) {
    // Given: two driven trucks on the route, the second assigned later and loaded
    Fixture f;
    const auto first = f.add_truck({6.5f, 4.5f});
    const auto second = f.add_truck({7.5f, 4.5f});
    const auto first_driver = f.add_driven(first, world::TruckLeg::ToStorage, world::HaulMode::Take, 1);
    const auto second_driver = f.add_driven(second, world::TruckLeg::ToStorage, world::HaulMode::Take, 2);
    f.inventory(second).add(world::items::Coal, 3);

    // When
    f.bus.publish(world::TruckHaulersRequested{f.route, world::HaulMode::Take, -1});

    // Then: the second truck is parked with its cargo, its driver out and idle; the first is untouched
    EXPECT_EQ(f.assignment(second), nullptr);
    EXPECT_EQ(f.inventory(second).count(world::items::Coal), 3);
    EXPECT_FALSE(f.registry.has<world::Passenger>(second_driver));
    EXPECT_EQ(f.registry.get<world::Worker>(second_driver)->state, world::WorkerState::Idle);
    EXPECT_FALSE(f.registry.has<world::TruckDriver>(second_driver));
    EXPECT_NE(f.assignment(first), nullptr);
    EXPECT_TRUE(f.registry.has<world::Passenger>(first_driver));
}

TEST(RouteTruckSystem, ATruckWhoseDriverIsGoneLeavesTheRoute) {
    // Given: a driven truck
    Fixture f;
    const auto truck = f.add_truck({6.5f, 4.5f});
    const auto driver = f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);

    // When: the driver is killed
    f.registry.destroy(driver);
    f.trucks.update(Frame);

    // Then
    EXPECT_EQ(f.assignment(truck), nullptr);
}

TEST(RouteTruckSystem, ADriverWhoseTruckIsDestroyedGoesIdle) {
    // Given: a driven truck
    Fixture f;
    const auto truck = f.add_truck({6.5f, 4.5f});
    const auto driver = f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);

    // When
    f.registry.destroy(truck);
    f.vehicles.update(Frame);
    f.trucks.update(Frame);

    // Then
    EXPECT_EQ(f.registry.get<world::Worker>(driver)->state, world::WorkerState::Idle);
    EXPECT_FALSE(f.registry.has<world::TruckDriver>(driver));
}

TEST(RouteTruckSystem, ADriverStaysAtTheWheelWhileTheWorkerSystemRuns) {
    // Given: a driven truck (a Working worker with no workplace)
    Fixture f;
    const auto truck = f.add_truck({6.5f, 4.5f});
    const auto driver = f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);

    // When
    f.workers.update(Frame);

    // Then
    EXPECT_EQ(f.registry.get<world::Worker>(driver)->state, world::WorkerState::Working);
}

TEST(RouteTruckSystem, ALowFuelTruckResupplyingPausesItsRouteAndResumesAfterRefuelling) {
    // Given: a low-fuel truck at the storage heading there, and an outpost with Fuel beside it
    Fixture f;
    const auto outpost = f.registry.create("building");
    world::make_building(f.registry, outpost,
                         *world::find_construction(world::BuildingType::StorageOutpost), {6, 4});
    f.registry.remove<world::ConstructionSite>(outpost);
    f.registry.get<world::LiquidInventory>(outpost)->add(world::items::Fuel, 1000);
    const auto truck = f.add_truck({6.5f, 1.5f});
    auto& fuel = *f.registry.get<world::FuelTank>(truck);
    fuel.tank.remove(world::items::Fuel, fuel.amount() - 10);
    f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);

    // When: it reaches the end of the leg
    f.trucks.update(Frame);

    // Then: it was sent to the outpost instead of onward, its route paused
    EXPECT_TRUE(f.registry.has<world::ResupplyOrder>(truck));
    EXPECT_EQ(f.assignment(truck)->leg, world::TruckLeg::ToDestination);

    // When: it drives there and refuels
    f.run(60 * 20);

    // Then: refuelled (a little burned driving on), order done, and the route goes on
    EXPECT_GT(f.registry.get<world::FuelTank>(truck)->amount(), 150);
    EXPECT_FALSE(f.registry.has<world::ResupplyOrder>(truck));
    EXPECT_TRUE(f.registry.has<world::PathFollower>(truck));
}

TEST(RouteTruckSystem, ATruckWithAResupplyOrderIsNotSentOnItsRoute) {
    // Given: a driven truck with a resupply order and no path
    Fixture f;
    const auto truck = f.add_truck({6.5f, 4.5f});
    f.add_driven(truck, world::TruckLeg::ToStorage, world::HaulMode::Take);
    f.registry.add(truck, world::ResupplyOrder{f.storage});

    // When
    f.trucks.update(Frame);

    // Then: it waits; once the order is gone the route sends it on
    EXPECT_FALSE(f.registry.has<world::PathFollower>(truck));
    f.registry.remove<world::ResupplyOrder>(truck);
    f.trucks.update(Frame);
    EXPECT_TRUE(f.registry.has<world::PathFollower>(truck));
}

TEST(RouteTruckSystem, ATruckThatGetsNoPathAsksAgainOnlyAfterTheRetryWait) {
    // Given: a driven truck away from its stop whose requests never end in a path (each
    // path the move orders give it is dropped at once, as when its stop is unreachable)
    Fixture f;
    const auto truck = f.add_truck({12.5f, 12.5f});
    f.add_driven(truck, world::TruckLeg::ToDestination, world::HaulMode::Take);
    int approaches = 0;
    const auto subscription = event::subscribe_scoped<world::UnitsApproachRequested>(
        f.bus, [&](const world::UnitsApproachRequested&) { ++approaches; });
    const int frames_per_wait = static_cast<int>(world::TruckPathRetrySeconds / Frame);

    // When: just under one wait, then past it
    for (int i = 0; i < frames_per_wait - 1; ++i) {
        f.trucks.update(Frame);
        f.registry.remove<world::PathFollower>(truck);
    }
    const int approaches_within_wait = approaches;
    for (int i = 0; i < 5; ++i) {
        f.trucks.update(Frame);
        f.registry.remove<world::PathFollower>(truck);
    }

    // Then: one request per wait instead of one per tick
    EXPECT_EQ(approaches_within_wait, 1);
    EXPECT_EQ(approaches, 2);
}
