#include <gtest/gtest.h>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction_builder.hpp"

namespace {

// A factory with two methods: "Big" (2 steel + 1 engine) and "Small" (1 steel).
world::Construction two_method_factory() {
    return world::ConstructionBuilder{"Factory", "icon"}
        .consumes(world::items::Steel, 2).consumes(world::items::Engine, 1)
        .spawns("big", "Big").crafts_per_second(1.0f)
        .method("Big")
        .consumes(world::items::Steel, 1)
        .spawns("small", "Small").crafts_per_second(2.0f)
        .method("Small")
        .storage(0)
        .build();
}

} // namespace

TEST(ConstructionBuilder, EachMethodKeepsOnlyTheRecipeWrittenForIt) {
    // Given / When
    const world::Construction factory = two_method_factory();

    // Then
    const auto& methods = factory.blueprint.find<world::ProductionMethods>()->methods;
    ASSERT_EQ(methods.size(), 2u);
    ASSERT_TRUE(methods[1].available());
    const world::Recipe& small = *methods[1].recipe;
    ASSERT_EQ(small.inputs.size(), 1u);
    EXPECT_EQ(small.inputs[0].count, 1);
    EXPECT_EQ(small.spawns->label, "Small");
    EXPECT_EQ(methods[0].recipe->inputs.size(), 2u);
}

TEST(ConstructionBuilder, ANewBuildingMakesItsFirstMethod) {
    // Given / When
    const world::Construction factory = two_method_factory();

    // Then
    EXPECT_EQ(factory.blueprint.find<world::Producer>()->recipe.spawns->label, "Big");
}

TEST(ConstructionBuilder, AnInputSharedByTwoMethodsGetsOneSection) {
    // Given
    const world::Construction factory = two_method_factory();
    world::SolidInventory inventory = *factory.blueprint.find<world::SolidInventory>();

    // When
    const int steel_left = inventory.add(world::items::Steel, 1000);

    // Then: one section of InputSlots stacks, not two
    const int room = static_cast<int>(world::ConstructionBuilder::InputSlots) * world::items::Steel.max_stack;
    EXPECT_EQ(steel_left, 1000 - room);
}
