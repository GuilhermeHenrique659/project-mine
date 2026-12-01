#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/save/codecs.hpp"
#include "scene/world/core/systems/production_method_system.hpp"

namespace {

// A Vehicle Factory from the catalog, plus an available method of its own ("Test Truck": 1
// steel each second, so the test does not hang on a catalog recipe) and one not available
// yet ("Hover Tank").
struct Fixture {
    core::Registry registry;
    core::EntityId id = 0;

    Fixture() { id = make_factory(); }

    core::EntityId make_factory() {
        const world::Construction& entry = *world::find_construction(world::BuildingType::VehicleFactory);
        const core::EntityId factory = registry.create("Vehicle Factory");
        world::make_building(registry, factory, entry, {1, 1});
        world::Recipe truck;
        truck.inputs = {{world::items::Steel, 1}};
        truck.rate = 1.0f;
        truck.spawns = world::UnitOutput{"test_truck", "Test Truck"};
        auto& methods = registry.get<world::ProductionMethods>(factory)->methods;
        methods.push_back({"Test Truck", truck});
        methods.push_back({"Hover Tank", std::nullopt});
        return factory;
    }

    std::size_t method(const std::string& name) const {
        return *world::find_production_method(*registry.get<world::ProductionMethods>(id), name);
    }
    const world::Producer& producer() const { return *registry.get<world::Producer>(id); }
};

} // namespace

TEST(ProductionMethods, SelectingAnotherMethodMakesItsRecipeFromScratch) {
    // Given: halfway through a Battle Tank
    Fixture f;
    f.registry.get<world::Producer>(f.id)->progress = 0.5f;

    // When
    const bool selected = world::select_production_method(f.registry, f.id, f.method("Test Truck"));

    // Then
    EXPECT_TRUE(selected);
    EXPECT_EQ(f.registry.get<world::ProductionMethods>(f.id)->selected, f.method("Test Truck"));
    ASSERT_TRUE(f.producer().recipe.spawns.has_value());
    EXPECT_EQ(f.producer().recipe.spawns->label, "Test Truck");
    EXPECT_EQ(f.producer().progress, 0.0f);
}

TEST(ProductionMethods, AVehicleNotAvailableYetCannotBeSelected) {
    // Given
    Fixture f;
    f.registry.get<world::Producer>(f.id)->progress = 0.5f;

    // When
    const bool selected = world::select_production_method(f.registry, f.id, f.method("Hover Tank"));

    // Then: still on the Battle Tank, progress kept
    EXPECT_FALSE(selected);
    EXPECT_EQ(f.registry.get<world::ProductionMethods>(f.id)->selected, f.method("Battle Tank"));
    EXPECT_EQ(f.producer().recipe.spawns->label, "Battle Tank");
    EXPECT_EQ(f.producer().progress, 0.5f);
}

TEST(ProductionMethods, AnIndexPastTheLastMethodIsRefused) {
    // Given
    Fixture f;
    const std::size_t count = f.registry.get<world::ProductionMethods>(f.id)->methods.size();

    // When / Then
    EXPECT_FALSE(world::select_production_method(f.registry, f.id, count));
}

TEST(ProductionMethods, ReselectingTheCurrentMethodKeepsItsProgress) {
    // Given
    Fixture f;
    f.registry.get<world::Producer>(f.id)->progress = 0.5f;

    // When
    const bool selected = world::select_production_method(f.registry, f.id, f.method("Battle Tank"));

    // Then
    EXPECT_TRUE(selected);
    EXPECT_EQ(f.producer().progress, 0.5f);
}

TEST(ProductionMethodSystem, APlayerRequestSwitchesTheFactory) {
    // Given
    Fixture f;
    event::EventBus bus;
    world::ProductionMethodSystem system(f.registry, bus);

    // When
    bus.publish(world::ProductionMethodRequested{f.id, f.method("Test Truck")});

    // Then
    EXPECT_EQ(f.producer().recipe.spawns->label, "Test Truck");
}

TEST(ProductionMethodSave, TheSelectedMethodSurvivesASave) {
    // Given
    Fixture f;
    world::select_production_method(f.registry, f.id, f.method("Test Truck"));
    const world::ProductionMethodCodec codec;
    world::Fields fields;
    codec.write(f.registry, f.id, fields);
    const core::EntityId loaded = f.make_factory();

    // When
    codec.read(f.registry, loaded, fields);

    // Then
    EXPECT_EQ(f.registry.get<world::Producer>(loaded)->recipe.spawns->label, "Test Truck");
}
