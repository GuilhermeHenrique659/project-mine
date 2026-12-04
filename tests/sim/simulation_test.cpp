#include <optional>
#include <gtest/gtest.h>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/faction.hpp"
#include "sim/simulation.hpp"

namespace {

constexpr world::FactionId Enemy{3};

core::EntityId add_unit(core::Registry& registry, world::FactionId faction) {
    const core::EntityId id = registry.create("Unit");
    world::set_owner(registry, id, faction);
    return id;
}

} // namespace

TEST(Simulation, SnapshotCountsEachEntityUnderItsOwnFactionOnly) {
    // Given
    core::Registry registry;
    registry.add(add_unit(registry, world::PlayerFaction), world::Worker{});
    registry.add(add_unit(registry, world::PlayerFaction), world::Worker{});
    registry.add(add_unit(registry, Enemy), world::Soldier{});

    // When
    const auto snapshots = sim::snapshot_factions(registry);

    // Then
    ASSERT_EQ(snapshots.size(), 2u);
    EXPECT_EQ(snapshots[0].workers, 2);
    EXPECT_EQ(snapshots[0].soldiers, 0);
    EXPECT_EQ(snapshots[1].workers, 0);
    EXPECT_EQ(snapshots[1].soldiers, 1);
}

TEST(Simulation, SnapshotSeparatesFinishedBuildingsFromConstructionSites) {
    // Given
    core::Registry registry;
    registry.add(add_unit(registry, Enemy), world::Building{});
    const core::EntityId site = add_unit(registry, Enemy);
    registry.add(site, world::Building{});
    registry.add(site, world::ConstructionSite{});

    // When
    const auto snapshots = sim::snapshot_factions(registry);

    // Then
    ASSERT_EQ(snapshots.size(), 1u);
    EXPECT_EQ(snapshots[0].buildings, 1);
    EXPECT_EQ(snapshots[0].sites, 1);
}

TEST(Simulation, SnapshotSumsWeaponsAndAmmoOverTheFactionsInventories) {
    // Given
    core::Registry registry;
    for (int i = 0; i < 2; ++i) {
        const core::EntityId id = add_unit(registry, Enemy);
        world::SolidInventory inventory(4);
        inventory.add(world::items::Weapon, 2);
        inventory.add(world::items::Ammo, 5);
        registry.add(id, std::move(inventory));
    }
    const core::EntityId other = add_unit(registry, world::PlayerFaction);
    world::SolidInventory other_inventory(4);
    other_inventory.add(world::items::Weapon, 3);
    registry.add(other, std::move(other_inventory));

    // When
    const auto snapshots = sim::snapshot_factions(registry);

    // Then
    ASSERT_EQ(snapshots.size(), 2u);
    EXPECT_EQ(snapshots[0].weapons, 3);
    EXPECT_EQ(snapshots[1].weapons, 4);
    EXPECT_EQ(snapshots[1].ammo, 10);
}

TEST(Simulation, SnapshotIgnoresUnownedEntitiesAndSortsByFaction) {
    // Given
    core::Registry registry;
    registry.add(add_unit(registry, world::NoFaction), world::Worker{});
    registry.add(add_unit(registry, Enemy), world::Worker{});
    registry.add(add_unit(registry, world::PlayerFaction), world::Worker{});

    // When
    const auto snapshots = sim::snapshot_factions(registry);

    // Then
    ASSERT_EQ(snapshots.size(), 2u);
    EXPECT_EQ(snapshots[0].faction, world::PlayerFaction);
    EXPECT_EQ(snapshots[1].faction, Enemy);
}

TEST(Simulation, RunReportsThePlayerAndTheThreeAiFactionsOfANewGame) {
    // Given
    const std::uint64_t seed = 7;

    // When
    const sim::SimResult result = sim::run_simulation(seed, 1);

    // Then
    EXPECT_EQ(result.seed, seed);
    ASSERT_EQ(result.factions.size(), 4u);
    EXPECT_EQ(result.factions[0].faction, world::PlayerFaction);
}

TEST(Simulation, WarTrackerCountsSoldiersAndBuildingsThatDisappearAsTheirFactionsLosses) {
    // Given
    core::Registry registry;
    const core::EntityId fallen = add_unit(registry, Enemy);
    registry.add(fallen, world::Soldier{});
    registry.add(add_unit(registry, Enemy), world::Soldier{});
    const core::EntityId mine = add_unit(registry, world::PlayerFaction);
    registry.add(mine, world::Building{});
    sim::WarTracker tracker;
    tracker.observe(registry);

    // When
    registry.destroy(fallen);
    registry.destroy(mine);
    tracker.observe(registry);
    const auto war = tracker.snapshot(registry);

    // Then
    ASSERT_EQ(war.size(), 2u);
    EXPECT_EQ(war[0].faction, world::PlayerFaction);
    EXPECT_EQ(war[0].buildings_lost, 1);
    EXPECT_EQ(war[1].soldiers, 1);
    EXPECT_EQ(war[1].soldiers_lost, 1);
}

TEST(Simulation, WarSnapshotSeparatesArmedSoldiersFromThoseOutOfAmmo) {
    // Given
    core::Registry registry;
    const core::EntityId armed = add_unit(registry, Enemy);
    registry.add(armed, world::Soldier{});
    auto& armed_bag = registry.add(armed, world::SolidInventory{4});
    armed_bag.add(world::items::Weapon, 1);
    armed_bag.add(world::items::Ammo, 10);
    const core::EntityId dry = add_unit(registry, Enemy);
    registry.add(dry, world::Soldier{});
    registry.add(dry, world::SolidInventory{4}).add(world::items::Weapon, 1);
    sim::WarTracker tracker;

    // When
    tracker.observe(registry);
    const auto war = tracker.snapshot(registry);

    // Then
    ASSERT_EQ(war.size(), 1u);
    EXPECT_EQ(war[0].armed, 1);
    EXPECT_EQ(war[0].out_of_ammo, 1);
}

TEST(Simulation, TraitOverridesReplaceTheSeededTraitsOfEveryAi) {
    // Given
    const std::uint64_t seed = 7;

    // When
    const sim::SimResult result = sim::run_simulation(seed, 1, 0, 0.9f, std::nullopt);
    const sim::SimResult seeded = sim::run_simulation(seed, 1);

    // Then
    for (std::size_t i = 1; i < result.factions.size(); ++i) {
        EXPECT_FLOAT_EQ(result.factions[i].aggressiveness, 0.9f);
        EXPECT_FLOAT_EQ(result.factions[i].conservativeness, seeded.factions[i].conservativeness);
    }
}

TEST(Simulation, SnapshotSplitsAmmoHeldInBuildingsFromAmmoCarriedByUnits) {
    // Given: a barracks holding 7 ammo and a soldier carrying 3
    core::Registry registry;
    const core::EntityId barracks = add_unit(registry, Enemy);
    registry.add(barracks, world::Building{});
    world::SolidInventory stock(4);
    stock.add(world::items::Ammo, 7);
    registry.add(barracks, std::move(stock));
    const core::EntityId soldier = add_unit(registry, Enemy);
    world::SolidInventory carried(4);
    carried.add(world::items::Ammo, 3);
    registry.add(soldier, std::move(carried));

    // When
    const auto snapshots = sim::snapshot_factions(registry);

    // Then
    ASSERT_EQ(snapshots.size(), 1u);
    EXPECT_EQ(snapshots[0].ammo, 10);
    EXPECT_EQ(snapshots[0].ammo_stock, 7);
}
