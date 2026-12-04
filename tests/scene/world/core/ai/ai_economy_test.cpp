#include <gtest/gtest.h>

#include <optional>

#include "core/registry.hpp"
#include "scene/world/core/ai/ai_economy.hpp"
#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/territory_claim.hpp"
#include "scene/world/core/territory.hpp"
#include "scene/world/core/construction/build_rules.hpp"
#include "scene/world/core/construction/construction.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace {

constexpr world::FactionId Rival{2};

// A rival base: its headquarters on (-2, -2) (5x5 around the spawn clearing), so its mines
// may be placed.
struct Base {
    core::Registry registry;
    world::Terrain terrain{7};

    Base() {
        world::track_buildings(registry);
        const core::EntityId hq = registry.create("Headquarters");
        registry.add(hq, world::Building{world::BuildingType::Headquarters, {-2, -2}, {5, 5}});
        world::set_owner(registry, hq, Rival);
    }

    const world::Construction& mine() const { return *world::find_construction(world::BuildingType::Mine); }

    core::EntityId holder(world::FactionId faction, int iron_ore, bool commander = false) {
        const core::EntityId id = registry.create(commander ? "Commander" : "Building");
        registry.add(id, world::SolidInventory{10});
        registry.get<world::SolidInventory>(id)->add(world::items::IronOre, iron_ore);
        world::set_owner(registry, id, faction);
        if (commander) {
            registry.add(id, world::AiCommander{});
        } else {
            registry.add(id, world::Building{world::BuildingType::Mine, {40, 40}, {2, 2}});
        }
        return id;
    }
};

bool on_iron(const world::Terrain& terrain, world::TileCoord tile) {
    return terrain.tile_at(tile) == world::TileType::IronOre;
}

} // namespace

TEST(NearestSite, IsAPlaceableTileOfTheWantedOre) {
    // Given
    Base base;

    // When
    const auto site = world::nearest_site(base.registry, base.terrain, base.mine(), Rival, {0, 0}, 64,
                                          [&](world::TileCoord tile) { return on_iron(base.terrain, tile); });

    // Then
    ASSERT_TRUE(site.has_value());
    EXPECT_TRUE(on_iron(base.terrain, *site));
    EXPECT_EQ(world::can_place(base.registry, base.mine(), *site, base.terrain, Rival), world::BuildResult::Ok);
}

TEST(NearestSite, SkipsASpotAlreadyTaken) {
    // Given: a building on the nearest iron site
    Base base;
    const auto iron = [&](world::TileCoord tile) { return on_iron(base.terrain, tile); };
    const auto first = world::nearest_site(base.registry, base.terrain, base.mine(), Rival, {0, 0}, 64, iron);
    ASSERT_TRUE(first.has_value());
    const core::EntityId taken = base.registry.create("Mine");
    base.registry.add(taken, world::Building{world::BuildingType::Mine, *first, {2, 2}});

    // When
    const auto second = world::nearest_site(base.registry, base.terrain, base.mine(), Rival, {0, 0}, 64, iron);

    // Then
    ASSERT_TRUE(second.has_value());
    EXPECT_NE(*second, *first);
    EXPECT_TRUE(on_iron(base.terrain, *second));
}

TEST(NearestSite, NothingWithinTheRadiusGivesNoSite) {
    // Given: the spawn clearing has no ore within 3 tiles
    Base base;

    // When
    const auto site = world::nearest_site(base.registry, base.terrain, base.mine(), Rival, {0, 0}, 3);

    // Then
    EXPECT_FALSE(site.has_value());
}

TEST(NearestSite, NeverLiesInAnotherFactionsTerritory) {
    // Given: the player claims a wide area right where the rival would build first
    Base base;
    const core::EntityId player = base.registry.create("Headquarters");
    base.registry.add(player, world::Building{world::BuildingType::Headquarters, {40, 40}, {5, 5}});
    base.registry.add(player, world::TerritoryClaim{10});
    world::set_owner(base.registry, player, world::PlayerFaction);
    const world::Construction& storage = *world::find_construction(world::BuildingType::Storage);

    // When
    const auto site = world::nearest_site(base.registry, base.terrain, storage, Rival, {42, 42}, 40);

    // Then
    ASSERT_TRUE(site.has_value());
    EXPECT_EQ(world::claimant_at(base.registry, *site), world::NoFaction);
    EXPECT_EQ(world::claimant_at(base.registry, {site->x + 4, site->y + 4}), world::NoFaction);
}

TEST(AiPayer, TheCommanderPaysWhenItHoldsTheWholeCost) {
    // Given
    Base base;
    const core::EntityId commander = base.holder(Rival, 100, true);
    base.holder(Rival, 500);

    // When
    const core::EntityId payer = world::ai_payer(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, commander);
}

TEST(AiPayer, OtherwiseABuildingOfItsOwnFactionHoldingTheWholeCostPays) {
    // Given: a short commander, another faction's rich building and its own rich mine
    Base base;
    base.holder(Rival, 99, true);
    base.holder(world::PlayerFaction, 500);
    const core::EntityId own = base.holder(Rival, 100);

    // When
    const core::EntityId payer = world::ai_payer(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, own);
}

TEST(AiPayer, NobodyPaysWhenNoInventoryOfTheFactionHoldsTheWholeCost) {
    // Given: 99 + 99, never 100 in one place
    Base base;
    base.holder(Rival, 99, true);
    base.holder(Rival, 99);

    // When
    const core::EntityId payer = world::ai_payer(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, 0u);
}

TEST(AiGatherCost, MovesWhatIsMissingFromSeveralBuildingsIntoTheCommander) {
    // Given: 60 in the commander, 30 + 30 in two mines: 120 in total for a 100 cost
    Base base;
    const core::EntityId commander = base.holder(Rival, 60, true);
    const core::EntityId first = base.holder(Rival, 30);
    const core::EntityId second = base.holder(Rival, 30);

    // When
    const core::EntityId payer = world::ai_gather_cost(base.registry, Rival, base.mine().cost);

    // Then: just the missing 40 moved, the commander pays
    EXPECT_EQ(payer, commander);
    EXPECT_EQ(base.registry.get<world::SolidInventory>(commander)->count(world::items::IronOre), 100);
    const int left = base.registry.get<world::SolidInventory>(first)->count(world::items::IronOre) +
                     base.registry.get<world::SolidInventory>(second)->count(world::items::IronOre);
    EXPECT_EQ(left, 20);
}

TEST(AiGatherCost, MovesNothingWhenTheTotalFallsShort) {
    // Given: 99 in total
    Base base;
    const core::EntityId commander = base.holder(Rival, 50, true);
    const core::EntityId building = base.holder(Rival, 49);

    // When
    const core::EntityId payer = world::ai_gather_cost(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, 0u);
    EXPECT_EQ(base.registry.get<world::SolidInventory>(commander)->count(world::items::IronOre), 50);
    EXPECT_EQ(base.registry.get<world::SolidInventory>(building)->count(world::items::IronOre), 49);
}

TEST(AiGatherCost, MovesNothingWhenTheCommanderHasNoRoom) {
    // Given: the total is held, but the commander's only slot is taken by coal
    Base base;
    const core::EntityId commander = base.registry.create("Commander");
    base.registry.add(commander, world::SolidInventory{1});
    base.registry.get<world::SolidInventory>(commander)->add(world::items::Coal, 1);
    base.registry.add(commander, world::AiCommander{});
    world::set_owner(base.registry, commander, Rival);
    const core::EntityId first = base.holder(Rival, 50);
    const core::EntityId second = base.holder(Rival, 50);

    // When
    const core::EntityId payer = world::ai_gather_cost(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, 0u);
    EXPECT_EQ(base.registry.get<world::SolidInventory>(first)->count(world::items::IronOre), 50);
    EXPECT_EQ(base.registry.get<world::SolidInventory>(second)->count(world::items::IronOre), 50);
}

TEST(AiGatherCost, NobodyGathersWithoutACommander) {
    // Given
    Base base;
    base.holder(Rival, 60);
    base.holder(Rival, 60);

    // When
    const core::EntityId payer = world::ai_gather_cost(base.registry, Rival, base.mine().cost);

    // Then
    EXPECT_EQ(payer, 0u);
}
