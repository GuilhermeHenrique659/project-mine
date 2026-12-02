#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/save/world_serializer.hpp"

namespace {

struct Fixture {
    world::EntityFactory factory = world::make_entity_factory();
    world::WorldSerializer serializer = world::make_world_serializer(factory);
    core::Registry saved;
    core::Registry loaded;

    world::FuelTank& only_loaded_fuel() {
        return *loaded.get<world::FuelTank>(loaded.entities().front().id);
    }
};

} // namespace

TEST(FuelSave, AHalfEmptyVehicleComesBackWithTheSameFuel) {
    // Given
    Fixture f;
    const core::EntityId tank = *f.factory.spawn(f.saved, world::BattleTankArchetype, "Battle Tank");
    f.saved.get<world::FuelTank>(tank)->tank.remove(world::items::Diesel, 170);

    // When
    f.serializer.restore(f.loaded, f.serializer.snapshot(f.saved));

    // Then: the capacity and burn rate come from the spec
    EXPECT_EQ(f.only_loaded_fuel().amount(), 130);
    EXPECT_EQ(f.only_loaded_fuel().capacity(), 300);
    EXPECT_FLOAT_EQ(f.only_loaded_fuel().per_tile, 0.5f);
}

TEST(FuelSave, AnEmptyTankStaysEmpty) {
    // Given
    Fixture f;
    const core::EntityId tank = *f.factory.spawn(f.saved, world::BattleTankArchetype, "Battle Tank");
    f.saved.get<world::FuelTank>(tank)->tank.remove(world::items::Diesel, 300);

    // When
    f.serializer.restore(f.loaded, f.serializer.snapshot(f.saved));

    // Then
    EXPECT_TRUE(f.only_loaded_fuel().empty());
}

TEST(FuelSave, ASaveWithoutFuelLeavesTheVehicleFull) {
    // Given
    Fixture f;
    f.factory.spawn(f.saved, world::BattleTankArchetype, "Battle Tank");
    auto records = f.serializer.snapshot(f.saved);
    for (auto& record : records) {
        record.fields.erase("fuel.amount");
    }

    // When
    f.serializer.restore(f.loaded, records);

    // Then
    EXPECT_EQ(f.only_loaded_fuel().amount(), 300);
}
