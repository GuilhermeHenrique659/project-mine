#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/collision.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/persistent.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/unit_production_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

// A finished, fully staffed Vehicle Factory on (1, 1) holding the parts of `tanks` tanks, run
// by a production system that can spawn entities.
struct VehicleFactoryFixture {
    core::Registry registry;
    world::Terrain terrain{7};
    world::EntityFactory factory = world::make_entity_factory();
    world::UnitProductionSystem spawning{registry, terrain, factory};
    core::EntityId id = 0;

    explicit VehicleFactoryFixture(int tanks, bool walled_in = false) {
        world::track_buildings(registry);
        if (walled_in) {
            // A wall over every tile the factory could spawn on; the factory sits inside it.
            const core::EntityId wall = registry.create("Wall");
            registry.add(wall, world::Building{world::BuildingType::Storage, {-9, -9}, {30, 30}});
        }
        const world::Construction& entry = *world::find_construction(world::BuildingType::VehicleFactory);
        id = registry.create("Vehicle Factory");
        world::make_building(registry, id, entry, {1, 1});
        registry.remove<world::ConstructionSite>(id);
        staff(id, entry.blueprint.find<world::Staffing>()->needed);
        auto& inventory = *registry.get<world::SolidInventory>(id);
        inventory.add(world::items::Engine, 12 * tanks);
        inventory.add(world::items::Weapon, 5 * tanks);
        inventory.add(world::items::Steel, 200 * tanks);
        inventory.add(world::items::Electronics, 200 * tanks);
        inventory.add(world::items::Tool, 100 * tanks);
    }

    // `count` workers assigned to `building`, standing on it.
    void staff(core::EntityId building, int count) {
        const world::WorldPoint at = registry.get<world::Position>(building)->point;
        for (int i = 0; i < count; ++i) {
            const core::EntityId worker = registry.create("Worker");
            registry.add(worker, world::Worker{world::WorkerState::Working, building});
            registry.add(worker, world::Position{at});
        }
    }

    int count(core::EntityId building, world::Item item) const {
        return registry.get<world::SolidInventory>(building)->count(item);
    }

    std::vector<core::EntityId> spawned(const std::string& archetype) const {
        std::vector<core::EntityId> found;
        for (const core::Entity& entity : registry.entities()) {
            const auto* persistent = registry.get<world::Persistent>(entity.id);
            if (persistent != nullptr && persistent->archetype == archetype) {
                found.push_back(entity.id);
            }
        }
        return found;
    }

    std::vector<core::EntityId> tanks() const { return spawned(world::BattleTankArchetype); }

    void run(int seconds) {
        for (int second = 0; second < seconds; ++second) {
            spawning.update(1.0f);
        }
    }
};

} // namespace

TEST(UnitProductionSystem, AStaffedVehicleFactoryRollsOutABattleTankBesideItAfterTwoMinutes) {
    // Given
    VehicleFactoryFixture f(1);

    // When: 119 s is not quite a tank, 120 s is
    f.run(119);
    const std::size_t before = f.tanks().size();
    f.run(1);

    // Then: outside the 12x12 footprint (1..12) with its whole hull clear of it (the tank
    // reaches a tile around its centre), every part used up
    EXPECT_EQ(before, 0u);
    ASSERT_EQ(f.tanks().size(), 1u);
    const world::WorldPoint at = f.registry.get<world::Position>(f.tanks()[0])->point;
    EXPECT_FALSE(world::body_blocked(f.registry, f.terrain, at, world::BattleTankBodyRadius));
    const world::TileCoord tile = world::tile_containing(at);
    EXPECT_GE(tile.x, -1);
    EXPECT_LE(tile.x, 14);
    EXPECT_GE(tile.y, -1);
    EXPECT_LE(tile.y, 14);
    EXPECT_EQ(f.count(f.id, world::items::Engine), 0);
    EXPECT_EQ(f.count(f.id, world::items::Weapon), 0);
    EXPECT_EQ(f.count(f.id, world::items::Steel), 0);
    EXPECT_EQ(f.count(f.id, world::items::Electronics), 0);
    EXPECT_EQ(f.count(f.id, world::items::Tool), 0);
}

TEST(UnitProductionSystem, ARolledOutVehicleBelongsToTheFactionOfItsFactory) {
    // Given
    VehicleFactoryFixture f(1);
    constexpr world::FactionId Rival{2};
    world::set_owner(f.registry, f.id, Rival);

    // When
    f.run(120);

    // Then
    ASSERT_EQ(f.tanks().size(), 1u);
    EXPECT_EQ(world::owner_of(f.registry, f.tanks()[0]), Rival);
}

TEST(UnitProductionSystem, AVehicleFactoryWithNoFreeTileAroundItStopsAndKeepsItsParts) {
    // Given
    VehicleFactoryFixture f(1, true);

    // When
    f.run(240);

    // Then
    EXPECT_TRUE(f.tanks().empty());
    EXPECT_EQ(f.count(f.id, world::items::Engine), 12);
    EXPECT_EQ(f.registry.get<world::BuildingStatus>(f.id)->reason, world::IdleReason::OutputFull);
}

TEST(UnitProductionSystem, AVehicleFactoryMissingAPartMakesNoTank) {
    // Given
    VehicleFactoryFixture f(1);
    f.registry.get<world::SolidInventory>(f.id)->remove(world::items::Weapon, 1);

    // When
    f.run(240);

    // Then
    EXPECT_TRUE(f.tanks().empty());
    EXPECT_EQ(f.registry.get<world::BuildingStatus>(f.id)->reason, world::IdleReason::MissingInput);
}

TEST(UnitProductionSystem, AVehicleFactorySwitchedToCargoTrucksRollsOutACargoTruck) {
    // Given: no tank parts, switched to Cargo Truck and stocked with one truck's parts
    VehicleFactoryFixture f(0);
    const auto& methods = *f.registry.get<world::ProductionMethods>(f.id);
    ASSERT_TRUE(world::select_production_method(
        f.registry, f.id, *world::find_production_method(methods, "Cargo Truck")));
    const world::Recipe& recipe = f.registry.get<world::Producer>(f.id)->recipe;
    for (const world::ItemStack& input : recipe.inputs) {
        f.registry.get<world::SolidInventory>(f.id)->add(input.item, input.count);
    }

    // When
    f.run(static_cast<int>(std::lround(1.0f / recipe.rate)));

    // Then
    EXPECT_EQ(f.spawned(world::CargoTruckArchetype).size(), 1u);
    EXPECT_TRUE(f.tanks().empty());
}
