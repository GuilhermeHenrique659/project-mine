#include <gtest/gtest.h>

#include <cmath>

#include "core/registry.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/territory.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/ai/api/registry_ai_world.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/items/item.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

TEST(RegistryAiWorld, PersonalityCarriesTheTraitsOfTheFactionsCommander) {
    // Given
    core::Registry registry;
    event::EventBus bus;
    const world::Terrain terrain(7);
    const world::RouteNetwork network{world::default_route_planner()};
    const world::EntityFactory factory = world::make_entity_factory();
    const core::EntityId commander = *factory.spawn(registry, world::AiCommanderArchetype, "AI");
    world::set_owner(registry, commander, world::FactionId{3});
    registry.get<world::AiCommander>(commander)->aggressiveness = 0.2f;
    registry.get<world::AiCommander>(commander)->conservativeness = 0.9f;
    const world::RegistryAiWorld world_view(registry, bus, terrain, network);

    // When
    const world::AiPersonality personality = world_view.personality(world::FactionId{3});

    // Then
    EXPECT_FLOAT_EQ(personality.aggressiveness, 0.2f);
    EXPECT_FLOAT_EQ(personality.conservativeness, 0.9f);
}

namespace {

constexpr world::FactionId Owner{3};

// A registry with a finished building of the owner on request.
struct Base {
    core::Registry registry;
    event::EventBus bus;
    const world::Terrain terrain{7};
    const world::RouteNetwork network{world::default_route_planner()};
    const world::EntityFactory factory = world::make_entity_factory();
    const world::RegistryAiWorld view{registry, bus, terrain, network};

    core::EntityId place(world::BuildingType type, world::TileCoord tile, bool finished = true) {
        const core::EntityId id = *factory.spawn(registry, world::BuildingArchetype, "Building");
        world::make_building(registry, id, *world::find_construction(type), tile);
        if (finished) {
            registry.remove<world::ConstructionSite>(id);
        }
        world::set_owner(registry, id, Owner);
        return id;
    }
};

} // namespace

TEST(RegistryAiWorld, WorkforceCountsWorkersAgainstTheStaffingOfItsBuildings) {
    // Given: two workers and a steelworks that needs more of them
    Base base;
    for (int i = 0; i < 2; ++i) {
        world::set_owner(base.registry, world::spawn_worker(base.registry, "Worker", {0.5f, 0.5f}), Owner);
    }
    base.place(world::BuildingType::Steelworks, {10, 10});
    const int needed = base.registry.get<world::Staffing>(
        base.place(world::BuildingType::Steelworks, {20, 10}))->needed;

    // When
    const world::AiWorkforce force = base.view.workforce(Owner);

    // Then: the builder reserve is not a job
    EXPECT_EQ(force.workers, 2);
    EXPECT_EQ(force.jobs, 2 * needed);
}

TEST(RegistryAiWorld, LackingCostIsTheFirstCostItemHeldLessThanAskedInTotal) {
    // Given: two storages that together hold the steel of a weapon factory but none of its tools
    Base base;
    const core::EntityId first = base.place(world::BuildingType::Storage, {10, 10});
    const core::EntityId second = base.place(world::BuildingType::Storage, {20, 10});
    base.registry.get<world::SolidInventory>(first)->add(world::items::Steel, 100);
    base.registry.get<world::SolidInventory>(second)->add(world::items::Steel, 100);

    // When / Then: tools are what is short
    EXPECT_EQ(base.view.lacking_cost(Owner, world::BuildingType::WeaponFactory), world::items::Tool);
    base.registry.get<world::SolidInventory>(first)->add(world::items::Tool, 100);
    EXPECT_FALSE(base.view.lacking_cost(Owner, world::BuildingType::WeaponFactory).has_value());
}

TEST(RegistryAiWorld, StorageFillIsTheShareOfSlotsTakenByAnyItem) {
    // Given: a storage with two of its slots taken, by different items
    Base base;
    EXPECT_FALSE(base.view.storage_fill(Owner).has_value());
    const core::EntityId storage = base.place(world::BuildingType::Storage, {10, 10});
    auto* inventory = base.registry.get<world::SolidInventory>(storage);
    inventory->add(world::items::IronOre, 100);
    inventory->add(world::items::Coal, 100);

    // When
    const std::optional<float> fill = base.view.storage_fill(Owner);

    // Then
    ASSERT_TRUE(fill.has_value());
    EXPECT_FLOAT_EQ(*fill, 2.0f / static_cast<float>(inventory->capacity()));
}

TEST(RegistryAiWorld, SupplyDistanceIsToTheNearestFinishedSupplyOfTheFaction) {
    // Given: a finished outpost 10 tiles east, a nearer one still unfinished, a plain storage
    Base base;
    EXPECT_FALSE(base.view.supply_distance(Owner, {0, 0}).has_value());
    const world::TileCoord far = world::building_centre(
        *base.registry.get<world::Building>(base.place(world::BuildingType::StorageOutpost, {30, 0})));
    base.place(world::BuildingType::StorageOutpost, {4, 0}, false);
    base.place(world::BuildingType::Storage, {2, 0});

    // When
    const std::optional<int> distance = base.view.supply_distance(Owner, {far.x - 10, far.y});

    // Then
    EXPECT_EQ(distance, 10);
}

namespace {

// The owner's headquarters at home and an enemy headquarters far east: the front.
world::TileCoord place_front(Base& base) {
    base.place(world::BuildingType::Headquarters, {0, 0});
    const core::EntityId enemy = base.place(world::BuildingType::Headquarters, {100, 0});
    world::set_owner(base.registry, enemy, world::FactionId{4});
    return *base.view.building_tile(enemy);
}

double away(world::TileCoord a, world::TileCoord b) {
    return std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
}

} // namespace

TEST(RegistryAiWorld, OutpostSiteIsTheOwnGroundNearestTheEnemyTargetNotHome) {
    // Given: an enemy headquarters far from home
    Base base;
    const world::TileCoord front = place_front(base);
    const world::TileCoord home = *base.view.home_of(Owner);

    // When
    const auto sites = base.view.candidate_sites(Owner, world::BuildingType::StorageOutpost, std::nullopt, {}, {});

    // Then: the site is outside the enemy's territory, much nearer the front than home is
    ASSERT_FALSE(sites.empty());
    EXPECT_NE(world::claimant_at(base.registry, sites.front()), world::FactionId{4});
    EXPECT_LT(away(sites.front(), front), away(home, front) - world::AiOutpostMinGain);
}

TEST(RegistryAiWorld, NoOutpostSiteWhenAnOwnSupplyAlreadyStandsNearTheFront) {
    // Given: an outpost at the edge of own ground, so no site gains the minimum distance
    Base base;
    place_front(base);
    base.place(world::BuildingType::StorageOutpost, {40, 0});

    // When
    const auto sites = base.view.candidate_sites(Owner, world::BuildingType::StorageOutpost, std::nullopt, {}, {});

    // Then
    EXPECT_TRUE(sites.empty());
}

TEST(RegistryAiWorld, NoOutpostSiteWithoutAnAttackTarget) {
    // Given: only the owner's headquarters
    Base base;
    base.place(world::BuildingType::Headquarters, {0, 0});

    // When
    const auto sites = base.view.candidate_sites(Owner, world::BuildingType::StorageOutpost, std::nullopt, {}, {});

    // Then
    EXPECT_TRUE(sites.empty());
}

TEST(RegistryAiWorld, BuildingTileIsTheCentreOfABuildingAndNoneOnceItIsGone) {
    // Given
    Base base;
    const core::EntityId outpost = base.place(world::BuildingType::StorageOutpost, {30, 0});
    const world::TileCoord centre = world::building_centre(*base.registry.get<world::Building>(outpost));

    // When / Then
    EXPECT_EQ(base.view.building_tile(outpost), centre);
    EXPECT_FALSE(base.view.building_tile(999999).has_value());
}

TEST(RegistryAiWorld, PowerDeficitIsTrueOnlyWhileTheFinishedConsumersDrawMoreThanTheRunningSupply) {
    // Given: a coal generator that is finished but without fuel, and a steelworks
    Base base;
    const core::EntityId generator = base.place(world::BuildingType::CoalGenerator, {10, 10});
    base.place(world::BuildingType::Steelworks, {20, 10});
    base.registry.get<world::Generator>(generator)->running = false;

    // When / Then: nothing runs, so the steelworks' draw is a deficit
    EXPECT_TRUE(base.view.power_deficit(Owner));

    // When / Then: once the generator runs, its supply covers the draw
    base.registry.get<world::Generator>(generator)->running = true;
    EXPECT_FALSE(base.view.power_deficit(Owner));
}

TEST(RegistryAiWorld, WithAFogOnlyBuildingsTheFactionKnowsOfAreAttackTargets) {
    // Given: the AI's headquarters and a player storage it has never seen
    Base base;
    base.place(world::BuildingType::Headquarters, {0, 0});
    const core::EntityId storage = base.place(world::BuildingType::Storage, {60, 0});
    world::set_owner(base.registry, storage, world::PlayerFaction);
    world::FogOfWar fog{0};
    fog.update(base.registry);
    const world::RegistryAiWorld fogged(base.registry, base.bus, base.terrain, base.network, &fog);
    const core::EntityId unseen = fogged.attack_target(Owner, 0);

    // When: a unit of the AI walks up to it
    const core::EntityId scout = base.registry.create("Scout");
    base.registry.add(scout, world::Position{{61.0f, 1.0f}});
    world::set_owner(base.registry, scout, Owner);
    fog.update(base.registry);

    // Then
    EXPECT_EQ(unseen, 0u);
    EXPECT_EQ(fogged.attack_target(Owner, 0), storage);
}

TEST(RegistryAiWorld, AugmentersListWhatEachFinishedFacilityCanPayAndWhoIsHeadingThere) {
    // Given: a finished facility holding the plating's steel and tools, an unfinished one, and
    // a soldier ordered to the first
    Base base;
    const core::EntityId facility = base.place(world::BuildingType::AugmentationFacility, {10, 10});
    base.place(world::BuildingType::AugmentationFacility, {30, 10}, false);
    auto& stock = *base.registry.get<world::SolidInventory>(facility);
    stock.add(world::items::Steel, 30);
    stock.add(world::items::Tool, 10);
    const core::EntityId soldier = world::spawn_soldier(base.registry, "Soldier", {0.5f, 0.5f});
    world::set_owner(base.registry, soldier, Owner);
    base.registry.add(soldier, world::AugmentOrder{facility, 0.0f, std::nullopt, false});

    // When
    const std::vector<world::AiAugmenter> found = base.view.augmenters(Owner);

    // Then
    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].id, facility);
    EXPECT_EQ(found[0].affordable, std::vector<world::Augment>{world::Augment::DermalPlating});
    EXPECT_EQ(found[0].incoming, 1);
}

TEST(RegistryAiWorld, AnUnpoweredFacilityIsNotAnAugmenter) {
    // Given: a soldier sent there would wait with no end
    Base base;
    const core::EntityId facility = base.place(world::BuildingType::AugmentationFacility, {10, 10});
    base.registry.get<world::PowerConsumer>(facility)->share = 0.0f;

    // When
    const std::vector<world::AiAugmenter> found = base.view.augmenters(Owner);

    // Then
    EXPECT_TRUE(found.empty());
}

TEST(RegistryAiWorld, AugmentableSoldiersAreTheIdleOnesNotYetSynthetic) {
    // Given: an idle plated soldier, a walking one, a synthetic one, one riding in a vehicle and a rival's
    Base base;
    const auto soldier = [&](world::FactionId faction) {
        const core::EntityId id = world::spawn_soldier(base.registry, "Soldier", {0.5f, 0.5f});
        world::set_owner(base.registry, id, faction);
        return id;
    };
    const core::EntityId plated = soldier(Owner);
    world::install_augment(base.registry, plated, world::Augment::DermalPlating);
    const core::EntityId walking = soldier(Owner);
    base.registry.add(walking, world::PathFollower{{{1, 1}}});
    const core::EntityId synthetic = soldier(Owner);
    for (int i = 0; i <= static_cast<int>(world::LastAugment); ++i) {
        world::install_augment(base.registry, synthetic, static_cast<world::Augment>(i));
    }
    const core::EntityId riding = soldier(Owner);
    base.registry.add(riding, world::Passenger{99});
    soldier(world::FactionId{4});

    // When
    const std::vector<world::AiAugmentable> found = base.view.augmentable_soldiers(Owner);

    // Then
    ASSERT_EQ(found.size(), 1u);
    EXPECT_EQ(found[0].soldier, plated);
    EXPECT_EQ(found[0].next, world::Augment::LegActuators);
}
