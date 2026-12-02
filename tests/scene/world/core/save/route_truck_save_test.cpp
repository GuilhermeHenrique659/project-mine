#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/route_truck.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/save/world_serializer.hpp"
#include "scene/world/core/systems/route_truck_system.hpp"
#include "scene/world/core/systems/vehicle_system.hpp"
#include "scene/world/core/systems/worker_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::TileCoord StorageTile{6, 0};
constexpr world::TileCoord MineTile{14, 0};

// A headquarters, a storage and a mine, a cargo truck on the route driven by a worker, saved
// and loaded into a second registry where the routes are rebuilt and the systems run (as in
// the game).
struct Fixture {
    Fixture() {
        build(world::BuildingType::Headquarters, {0, 0});
        storage = build(world::BuildingType::Storage, StorageTile);
        mine = build(world::BuildingType::Mine, MineTile);
        truck = *factory.spawn(saved, world::CargoTruckArchetype, "Cargo Truck");
        driver = *factory.spawn(saved, world::WorkerArchetype, "Worker");
        saved.get<world::Worker>(driver)->state = world::WorkerState::Working;
        world::board(saved, truck, driver);
    }

    core::EntityId build(world::BuildingType type, world::TileCoord tile) {
        const core::EntityId id = *factory.spawn(saved, world::BuildingArchetype, "Building");
        world::make_building(saved, id, *world::find_construction(type), tile);
        saved.remove<world::ConstructionSite>(id);
        return id;
    }

    core::EntityId loaded_truck() {
        core::EntityId found = 0;
        loaded.each<world::Vehicle>([&](core::EntityId id, world::Vehicle&) { found = id; });
        return found;
    }

    core::EntityId loaded_worker() {
        core::EntityId found = 0;
        loaded.each<world::Worker>([&](core::EntityId id, world::Worker&) { found = id; });
        return found;
    }

    void save_and_load() {
        serializer.restore(loaded, serializer.snapshot(saved));
        network.rebuild(loaded, terrain);
        workers.update(0.0f);
        vehicles.update(0.0f);
        trucks.update(0.0f);
    }

    world::EntityFactory factory = world::make_entity_factory();
    world::WorldSerializer serializer = world::make_world_serializer(factory);
    world::Terrain terrain{7};
    core::Registry saved;
    core::Registry loaded;
    event::EventBus bus;
    world::RouteNetwork network{world::default_route_planner()};
    world::WorkerSystem workers{loaded, bus, factory, terrain};
    world::VehicleSystem vehicles{loaded, bus, terrain};
    world::RouteTruckSystem trucks{loaded, bus, network};
    core::EntityId storage = 0;
    core::EntityId mine = 0;
    core::EntityId truck = 0;
    core::EntityId driver = 0;
};

} // namespace

TEST(RouteTruckSave, ATruckKeepsItsRouteModeAndLegAndAsksAnIdleWorkerToDriveAgain) {
    // Given: a truck on the route, in Both mode, heading to the mine
    Fixture f;
    f.saved.add(f.truck, world::RouteTruck{{f.storage, f.mine}, world::HaulMode::Both,
                                           world::TruckLeg::ToDestination, f.driver, true, 1});

    // When
    f.save_and_load();

    // Then: the route is found by building tiles, the driver (not saved) is requested again
    const auto* truck = f.loaded.get<world::RouteTruck>(f.loaded_truck());
    ASSERT_NE(truck, nullptr);
    EXPECT_EQ(truck->mode, world::HaulMode::Both);
    EXPECT_EQ(truck->leg, world::TruckLeg::ToDestination);
    EXPECT_EQ(f.loaded.get<world::Building>(truck->route.from)->tile, StorageTile);
    EXPECT_EQ(f.loaded.get<world::Building>(truck->route.to)->tile, MineTile);
    EXPECT_EQ(truck->driver, f.loaded_worker());
    EXPECT_EQ(f.loaded.get<world::Worker>(truck->driver)->state, world::WorkerState::Working);
    EXPECT_FALSE(truck->boarded);
}

TEST(RouteTruckSave, ATruckKeepsTheTimeItStillHasToWaitAtItsStop) {
    // Given: a truck with 2.5 s left of loading
    Fixture f;
    f.saved.add(f.truck, world::RouteTruck{{f.storage, f.mine}, world::HaulMode::Take,
                                           world::TruckLeg::ToStorage, f.driver, true, 1, 2.5f});

    // When
    f.save_and_load();

    // Then
    const auto* truck = f.loaded.get<world::RouteTruck>(f.loaded_truck());
    ASSERT_NE(truck, nullptr);
    EXPECT_FLOAT_EQ(truck->busy, 2.5f);
}

TEST(RouteTruckSave, ATruckWhoseBuildingIsGoneLoadsParkedOffTheRoute) {
    // Given
    Fixture f;
    f.saved.add(f.truck, world::RouteTruck{{f.storage, f.mine}, world::HaulMode::Take,
                                           world::TruckLeg::ToStorage, f.driver, true, 1});
    auto records = f.serializer.snapshot(f.saved);
    for (auto& record : records) {
        if (record.fields.count("truck.to.x") != 0) {
            record.fields["truck.to.x"] = "99";
        }
    }

    // When
    f.serializer.restore(f.loaded, records);
    f.network.rebuild(f.loaded, f.terrain);
    f.trucks.update(0.0f);

    // Then
    EXPECT_EQ(f.loaded.get<world::RouteTruck>(f.loaded_truck()), nullptr);
}
