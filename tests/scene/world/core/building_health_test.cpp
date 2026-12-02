#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/construction/construction_builder.hpp"
#include "scene/world/core/damage.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/events/dev_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/build_system.hpp"
#include "scene/world/core/systems/dev_system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::TileCoord Spot{10, 10};

struct Fixture {
    core::Registry registry;
    event::EventBus bus;
    world::EntityFactory factory = world::make_entity_factory();
    world::Terrain terrain{7};
    world::ConstructionWorkSystem work{registry, bus};
    world::DevSystem dev{registry, bus, factory, terrain};

    // A building of the catalog entry on Spot: a site while its effort is above zero.
    core::EntityId building(world::BuildingType type) {
        const core::EntityId id = *factory.spawn(registry, world::BuildingArchetype, "Building");
        world::make_building(registry, id, *world::find_construction(type), Spot);
        world::set_owner(registry, id, world::PlayerFaction);
        return id;
    }

    // A builder standing next to `site`, working at 10 units per second.
    void put_builder_on(core::EntityId site) {
        const core::EntityId builder = registry.create("Builder");
        registry.add(builder, world::Position{*registry.get<world::Position>(site)});
        registry.add(builder, world::Builder{10.0f, site});
        world::set_owner(registry, builder, world::PlayerFaction);
    }

    world::Health& health(core::EntityId id) { return *registry.get<world::Health>(id); }
    float effort(core::EntityId id) { return registry.get<world::ConstructionSite>(id)->effort; }
};

} // namespace

TEST(BuildingHealth, ACatalogEntryWithoutHealthGetsTheDefaultPerFootprintTile) {
    // Given / When
    const world::Construction entry = world::ConstructionBuilder{"Block", "icon"}.size(3, 2).build();

    // Then
    const world::Health* health = entry.blueprint.find<world::Health>();
    ASSERT_NE(health, nullptr);
    EXPECT_EQ(health->max, 6 * world::ConstructionBuilder::DefaultBuildingHealthPerTile);
}

TEST(BuildingHealth, AnExplicitHealthOverridesTheDefault) {
    // Given / When
    const world::Construction entry = world::ConstructionBuilder{"Fort", "icon"}.size(3, 2).health(2000).build();

    // Then
    EXPECT_EQ(entry.blueprint.find<world::Health>()->max, 2000);
}

TEST(BuildingHealth, TheHeadquartersStandsFinishedWithItsOwnHealth) {
    // Given
    Fixture f;

    // When
    const core::EntityId hq = f.building(world::BuildingType::Headquarters);

    // Then
    EXPECT_EQ(f.health(hq).max, 1500);
    EXPECT_EQ(f.health(hq).current, 1500);
}

TEST(BuildingHealth, DamageReachingZeroDestroysABuildingAndFreesItsTiles) {
    // Given
    Fixture f;
    const core::EntityId id = f.building(world::BuildingType::Headquarters);
    ASSERT_EQ(world::building_at(f.registry, Spot), id);

    // When
    world::apply_damage(f.registry, id, f.health(id).max);

    // Then
    EXPECT_EQ(f.registry.find(id), nullptr);
    EXPECT_EQ(world::building_at(f.registry, Spot), 0u);
}

TEST(BuildingHealth, ANewSiteStartsAtATenthOfItsMaximum) {
    // Given / When
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);

    // Then
    ASSERT_TRUE(f.registry.has<world::ConstructionSite>(site));
    EXPECT_EQ(f.health(site).current, f.health(site).max / 10);
}

TEST(BuildingHealth, ASiteGainsHealthAsTheWorkAdvances) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);
    f.put_builder_on(site);
    const int start = f.health(site).current;
    const float half_the_work = f.effort(site) / 2.0f / 10.0f; // seconds at 10 units per second

    // When
    f.work.update(half_the_work);

    // Then
    const int expected = start + (f.health(site).max - start) / 2;
    EXPECT_NEAR(f.health(site).current, expected, 1);
}

TEST(BuildingHealth, DamageTakenWhileBuildingIsKeptAfterCompletion) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);
    f.put_builder_on(site);
    f.work.update(1.0f);
    world::apply_damage(f.registry, site, 5);

    // When
    f.work.update(f.effort(site)); // far more than the work left

    // Then
    ASSERT_FALSE(f.registry.has<world::ConstructionSite>(site));
    EXPECT_EQ(f.health(site).current, f.health(site).max - 5);
}

TEST(BuildingHealth, ASiteDestroyedBeforeItIsFinishedIsRemovedLikeAnyBuilding) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);

    // When
    world::apply_damage(f.registry, site, f.health(site).current);

    // Then
    EXPECT_EQ(f.registry.find(site), nullptr);
}

TEST(BuildingHealth, TheDevFinishCheatLeavesAnUndamagedSiteAtFullHealth) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);

    // When
    f.bus.publish(world::DevFinishConstructionRequested{world::PlayerFaction});

    // Then
    ASSERT_FALSE(f.registry.has<world::ConstructionSite>(site));
    EXPECT_EQ(f.health(site).current, f.health(site).max);
}

TEST(BuildingHealth, TheDevFinishCheatKeepsTheDamageADamagedSiteTook) {
    // Given
    Fixture f;
    const core::EntityId site = f.building(world::BuildingType::Mine);
    world::apply_damage(f.registry, site, 5);

    // When
    f.bus.publish(world::DevFinishConstructionRequested{world::PlayerFaction});

    // Then
    EXPECT_EQ(f.health(site).current, f.health(site).max - 5);
}
