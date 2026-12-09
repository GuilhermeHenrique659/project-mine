#include <gtest/gtest.h>

#include <algorithm>

#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/brain/ai_brain.hpp"
#include "scene/world/core/ai/brain/priorities.hpp"
#include "support/fake_ai_world.hpp"

namespace {

using namespace world;

constexpr FactionId Faction{2};

const std::vector<AiBuildStep> OneStorage{{BuildingType::Storage, std::nullopt}};

} // namespace

TEST(AiBrain, AsksForTheFirstUndoneBuildStep) {
    // Given
    test::FakeAiWorld fake;
    fake.sites = {TileCoord{5, 5}};
    AiBrain brain(fake, OneStorage);

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::Storage);
    EXPECT_EQ(builds[0].tile, (TileCoord{5, 5}));
}

TEST(AiBrain, SkipsABuildStepAlreadyBuilt) {
    // Given
    test::FakeAiWorld fake;
    fake.built = 1;
    fake.sites = {TileCoord{5, 5}};
    AiBrain brain(fake, OneStorage);

    // When
    brain.think(Faction, 0.0f);

    // Then: the opening's storage is not built again (the planner may build others)
    for (const Build& build : fake.sent_of<Build>()) {
        EXPECT_NE(build.type, BuildingType::Storage);
    }
}

TEST(AiBrain, DoesNothingWithoutAHeadquarters) {
    // Given
    test::FakeAiWorld fake;
    fake.home = std::nullopt;
    fake.sites = {TileCoord{5, 5}};
    AiBrain brain(fake, OneStorage);

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent.empty());
}

TEST(AiBrain, DoesNotLookAgainForASiteBeforeTheRetryInterval) {
    // Given: no site anywhere
    test::FakeAiWorld fake;
    AiBrain brain(fake, OneStorage);
    brain.think(Faction, 0.0f);
    const int first = fake.site_queries;

    // When
    brain.think(Faction, AiSiteRetryInterval - 1.0f);
    const int too_soon = fake.site_queries;
    brain.think(Faction, AiSiteRetryInterval + 1.0f);

    // Then
    EXPECT_EQ(too_soon, first);
    EXPECT_GT(fake.site_queries, first);
}

TEST(AiBrain, RecruitsUpToTheArmySize) {
    // Given: three barracks with weapons, the army one short of full
    test::FakeAiWorld fake;
    fake.soldiers = {3 * AiArmySize - 1, 0};
    fake.barracks = {{10, 5, 500}, {11, 5, 500}, {12, 5, 500}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 1u);
}

WorkplaceEntry workplace(core::EntityId id, int assigned, int needed) {
    WorkplaceEntry entry;
    entry.id = id;
    entry.assigned = assigned;
    entry.needed = needed;
    return entry;
}

TEST(AiBrain, DoesNotRecruitAtABarracksWithoutAmmoForTheRecruit) {
    // Given: a barracks with a weapon but no ammo
    test::FakeAiWorld fake;
    fake.soldiers = {1, 0};
    fake.barracks = {{10, 5, 0}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Recruit>().empty());
}

TEST(AiBrain, RecruitsAtABarracksHoldingAWeaponAndAFullAmmoStack) {
    // Given
    test::FakeAiWorld fake;
    fake.soldiers = {1, 0};
    fake.barracks = {{10, 5, items::Ammo.max_stack}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 1u);
}

TEST(AiBrain, RecruitsWhenTheAmmoForTheRecruitWaitsInTheStorages) {
    // Given: a barracks with a weapon and no ammo yet, a full stack in the storages
    test::FakeAiWorld fake;
    fake.soldiers = {1, 0};
    fake.barracks = {{10, 5, 0}};
    fake.ammo_stock = items::Ammo.max_stack;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 1u);
}

TEST(AiBrain, AFactoryIsStaffedBeforeTheMines) {
    // Given
    test::FakeAiWorld fake;
    fake.idle = AiBuilderReserve + 10;
    fake.factories = {20};
    fake.workplace_list = {workplace(21, 0, 10), workplace(20, 0, 10)};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto assigned = fake.sent_of<AssignWorkers>();
    ASSERT_EQ(assigned.size(), 1u);
    EXPECT_EQ(assigned[0].workplace, 20u);
}

TEST(AiBrain, AMineGetsItsMinimumCrewBeforeAFactoryIsStaffed) {
    // Given: few idle workers, a factory and a mine of an ore the storages lack
    test::FakeAiWorld fake;
    fake.idle = AiBuilderReserve + AiMineMinimumCrew;
    fake.factories = {20};
    fake.mine_ores.emplace(21, items::IronOre);
    fake.workplace_list = {workplace(20, 0, 10), workplace(21, 0, 10)};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto assigned = fake.sent_of<AssignWorkers>();
    ASSERT_EQ(assigned.size(), 1u);
    EXPECT_EQ(assigned[0].workplace, 21u);
    EXPECT_EQ(assigned[0].count, AiMineMinimumCrew);
}

TEST(AiBrain, AMineWithSurplusOreGetsNoMinimumCrew) {
    // Given: the same, but the storages already hold plenty of the ore
    test::FakeAiWorld fake;
    fake.idle = AiBuilderReserve + AiMineMinimumCrew;
    fake.factories = {20};
    fake.ore_stock = AiOreSurplus;
    fake.mine_ores.emplace(21, items::IronOre);
    fake.workplace_list = {workplace(20, 0, 10), workplace(21, 0, 10)};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto assigned = fake.sent_of<AssignWorkers>();
    ASSERT_EQ(assigned.size(), 1u);
    EXPECT_EQ(assigned[0].workplace, 20u);
}

TEST(AiBrain, AttackOrdersOnlySoldiersNotAlreadyOnTheTarget) {
    // Given: a full attack group, one soldier already ordered on the target
    test::FakeAiWorld fake;
    for (core::EntityId id = 1; id <= 12; ++id) {
        fake.armed.push_back(id);
    }
    fake.target = 99;
    fake.orders[12] = 99;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto attacks = fake.sent_of<Attack>();
    ASSERT_EQ(attacks.size(), 1u);
    EXPECT_EQ(attacks[0].target, 99u);
    for (const core::EntityId soldier : attacks[0].units) {
        EXPECT_NE(soldier, 12u);
    }
    EXPECT_FALSE(attacks[0].units.empty());
}

namespace {

AiPersonality personality_of(float aggressiveness, float conservativeness) {
    AiPersonality personality;
    personality.aggressiveness = aggressiveness;
    personality.conservativeness = conservativeness;
    return personality;
}

} // namespace

TEST(AiPriorities, TheNeutralPersonalityKeepsTheTuningNumbers) {
    // Given
    const AiPersonality neutral;

    // When
    const AiPriorities priorities = ai_priorities(neutral);

    // Then
    EXPECT_EQ(priorities.attack_army, AiAttackArmySize);
    EXPECT_EQ(priorities.home_guard, AiHomeGuard);
    EXPECT_EQ(priorities.army_per_barracks, AiArmySize);
    EXPECT_FLOAT_EQ(priorities.power_margin, AiPowerMargin);
    EXPECT_FLOAT_EQ(priorities.danger_aversion, neutral.danger_aversion);
}

TEST(AiPriorities, AnAggressiveAiAttacksWithFewerAndKeepsASmallerGuard) {
    // Given
    const AiPersonality aggressive = personality_of(1.0f, 0.5f);
    const AiPersonality conservative = personality_of(0.0f, 1.0f);

    // When
    const AiPriorities bold = ai_priorities(aggressive);
    const AiPriorities careful = ai_priorities(conservative);

    // Then
    EXPECT_LT(bold.attack_army, careful.attack_army);
    EXPECT_LT(bold.home_guard, careful.home_guard);
    EXPECT_GE(bold.home_guard, 1);
    EXPECT_LT(bold.home_guard, bold.attack_army);
}

TEST(AiBrain, TheArmyCapGrowsWithTheBarracks) {
    // Given: a full army for one barracks
    test::FakeAiWorld fake;
    fake.soldiers = {AiArmySize, 0};
    fake.barracks = {{10, 5, 500}};
    AiBrain brain(fake, {});

    // When: only one barracks, then a second one
    brain.think(Faction, 0.0f);
    const std::size_t with_one = fake.sent_of<Recruit>().size();
    fake.barracks = {{10, 5, 500}, {11, 5, 500}};
    brain.think(Faction, 1.0f);

    // Then
    EXPECT_EQ(with_one, 0u);
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 2u);
}

TEST(AiBrain, AConservativeAiKeepsABiggerPowerMargin) {
    // Given: a quarter of the power free, a storage to build
    test::FakeAiWorld fake;
    fake.power_free = 0.25f;
    fake.sites = {TileCoord{5, 5}};
    AiBrain neutral_brain(fake, OneStorage);
    neutral_brain.think(Faction, 0.0f);
    const auto neutral_builds = fake.sent_of<Build>();
    fake.sent.clear();
    fake.personality_value = personality_of(0.5f, 1.0f);
    AiBrain careful_brain(fake, OneStorage);

    // When
    careful_brain.think(Faction, 0.0f);

    // Then: the neutral AI builds the storage, the conservative one a generator first
    ASSERT_EQ(neutral_builds.size(), 1u);
    EXPECT_EQ(neutral_builds[0].type, BuildingType::Storage);
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::CoalGenerator);
}

// A faction past its (empty) opening that lacks Housing (workers below jobs) and more.
test::FakeAiWorld planning_fake() {
    test::FakeAiWorld fake;
    fake.workforce_value = {10, 14};
    fake.sites = {TileCoord{5, 5}};
    return fake;
}

TEST(AiPlanner, BuildsTheTopNeedAfterTheOpening) {
    // Given: jobs exceed workers, and a chain link is affordable too
    test::FakeAiWorld fake = planning_fake();
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::House);
}

TEST(AiPlanner, SavesUpForAnUnaffordableTopNeedInsteadOfBuildingALowerOne) {
    // Given: the house cannot be paid for, anything else can
    test::FakeAiWorld fake = planning_fake();
    fake.payer_by_type[BuildingType::House] = 0;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

// The top need is a weapon factory (the first missing link of the chain), its payer is lacking.
test::FakeAiWorld producer_fake() {
    test::FakeAiWorld fake = planning_fake();
    fake.workforce_value = {10, 10};
    fake.payer_by_type[BuildingType::WeaponFactory] = 0;
    fake.built_by_type[BuildingType::Steelworks] = 1;
    fake.built_by_type[BuildingType::ElectronicFactory] = 1;
    fake.built_by_type[BuildingType::ToolFactory] = 1;
    fake.lacking_by_type[BuildingType::WeaponFactory] = items::Steel;
    return fake;
}

TEST(AiPlanner, BuildsTheProducerOfTheGoodAnUnaffordableNeedLacks) {
    // Given: the weapon factory lacks steel, a steelworks can be paid for
    test::FakeAiWorld fake = producer_fake();
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::Steelworks);
}

TEST(AiPlanner, FollowsTheLackingCostOfTheProducerDownToAMine) {
    // Given: the steelworks lacks iron ore too
    test::FakeAiWorld fake = producer_fake();
    fake.payer_by_type[BuildingType::Steelworks] = 0;
    fake.lacking_by_type[BuildingType::Steelworks] = items::IronOre;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::Mine);
}

TEST(AiPlanner, SavesUpWhenTheCostIsHeldInTotalButNoSingleInventoryPaysIt) {
    // Given: no payer and no lacking item
    test::FakeAiWorld fake = producer_fake();
    fake.lacking_by_type.clear();
    fake.gathered = 0;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiPlanner, BuildsWithTheGatheredPayerWhenTheCostIsHeldInTotalButByNoSingleInventory) {
    // Given: no payer, no lacking item, and the world can gather the cost into one
    test::FakeAiWorld fake = producer_fake();
    fake.lacking_by_type.clear();
    fake.gathered = 77;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].payer, 77u);
}

TEST(AiPlanner, SavesUpWhenTheProducerChainIsLongerThanTheDepth) {
    // Given: every building lacks a good that only another building makes, in a cycle
    test::FakeAiWorld fake = producer_fake();
    fake.payer_by_type[BuildingType::Steelworks] = 0;
    fake.payer_by_type[BuildingType::ToolFactory] = 0;
    fake.payer_by_type[BuildingType::ElectronicFactory] = 0;
    fake.lacking_by_type[BuildingType::Steelworks] = items::Tool;
    fake.lacking_by_type[BuildingType::ToolFactory] = items::Electronics;
    fake.lacking_by_type[BuildingType::ElectronicFactory] = items::Steel;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiPlanner, RetriesANeedWithoutASiteLaterAndBuildsTheNextMeanwhile) {
    // Given: no site for a house, a site for everything else
    test::FakeAiWorld fake = planning_fake();
    fake.sites_by_type[BuildingType::House] = {};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);
    const auto first = fake.sent_of<Build>();
    const int queries = fake.site_queries;
    fake.sent.clear();
    brain.think(Faction, 1.0f);
    const int queries_on_cooldown = fake.site_queries;
    fake.sent.clear();
    fake.sites_by_type[BuildingType::House] = {TileCoord{7, 7}};
    brain.think(Faction, AiSiteRetryInterval + 1.0f);

    // Then: the lower need goes ahead, the house is not searched on cooldown, then it is built
    ASSERT_FALSE(first.empty());
    EXPECT_NE(first[0].type, BuildingType::House);
    EXPECT_EQ(queries_on_cooldown - queries, 1);
    const auto later = fake.sent_of<Build>();
    ASSERT_EQ(later.size(), 1u);
    EXPECT_EQ(later[0].type, BuildingType::House);
}

TEST(AiPlanner, KeepsBuildingEveryThinkWithNoEnd) {
    // Given
    test::FakeAiWorld fake = planning_fake();
    AiBrain brain(fake, {});

    // When: many thinks, each time the last building is done
    for (int think = 0; think < 20; ++think) {
        brain.think(Faction, static_cast<float>(think));
    }

    // Then
    EXPECT_EQ(fake.sent_of<Build>().size(), 20u);
}

TEST(AiPlanner, WaitsWhileAConstructionSiteStands) {
    // Given
    test::FakeAiWorld fake = planning_fake();
    fake.construction_site = true;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiPlanner, DoesNotStartBeforeTheOpeningIsDone) {
    // Given: the opening's storage is undone, no site for it
    test::FakeAiWorld fake = planning_fake();
    fake.sites_by_type[BuildingType::Storage] = {};
    AiBrain brain(fake, OneStorage);

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiPlanner, SavesUpWhenTheProducerOfTheLackingGoodCouldNotBePowered) {
    // Given: the weapon factory lacks steel, a steelworks can be paid for but its power is short
    test::FakeAiWorld fake = producer_fake();
    fake.unpowered = {BuildingType::Steelworks};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiPlanner, BuildsACoalMineWhenPowerIsShortAndAGeneratorStarvesForLowCoal) {
    // Given: a power deficit tops the needs, a generator waits for coal and coal runs low
    test::FakeAiWorld fake = planning_fake();
    fake.deficit = true;
    fake.starving = true;
    fake.ore_stock = 0;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_EQ(builds[0].type, BuildingType::Mine);
}

TEST(AiPlanner, BuildsTheNextNeedWhenTheCoalMineForAStarvingGeneratorHasNoSite) {
    // Given: a power deficit tops the needs, a generator starves for coal, no site for a mine
    test::FakeAiWorld fake = planning_fake();
    fake.deficit = true;
    fake.starving = true;
    fake.ore_stock = 0;
    fake.sites_by_type[BuildingType::Mine] = {};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then: a lower need goes ahead instead of the planner stalling
    const auto builds = fake.sent_of<Build>();
    ASSERT_EQ(builds.size(), 1u);
    EXPECT_NE(builds[0].type, BuildingType::Mine);
}

TEST(AiPlanner, WaitsForTheHaulersWhenAGeneratorStarvesWithCoalInStock) {
    // Given: a power deficit tops the needs, a generator waits for coal, but coal is in stock
    test::FakeAiWorld fake = planning_fake();
    fake.deficit = true;
    fake.starving = true;
    fake.stock[world::ItemType::Coal] = world::AiLowStock;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
}

TEST(AiBrain, DoesNotRecruitWhileTheAmmoOnlyCoversTheDrySoldiers) {
    // Given: a barracks with a weapon, one armed soldier dry, ammo for that soldier only
    test::FakeAiWorld fake;
    fake.soldiers = {1, 0, 1};
    fake.barracks = {{10, 5, 0}};
    fake.ammo_stock = items::Ammo.max_stack;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Recruit>().empty());

    // And: ammo for the dry soldier and the recruit
    fake.ammo_stock = 2 * items::Ammo.max_stack;
    brain.think(Faction, 1.0f);
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 1u);
}

namespace {

LogisticEntry supply_route(core::EntityId from, core::EntityId to, BuildingType to_type) {
    LogisticEntry route;
    route.key = {from, to};
    route.length = 4;
    route.to_type = to_type;
    return route;
}

int haulers_requested(const test::FakeAiWorld& fake, core::EntityId to) {
    int total = 0;
    for (const RequestHaulers& request : fake.sent_of<RequestHaulers>()) {
        total += request.route.to == to ? request.count : 0;
    }
    return total;
}

} // namespace

TEST(AiBrain, DrySoldiersWithAmmoInStockGetTheSupplyRoutesTheMaximumHaulers) {
    // Given: a short route to a barracks and one to a factory, workers to spare
    test::FakeAiWorld fake;
    fake.idle = AiBuilderReserve + 40;
    fake.route_list = {supply_route(1, 20, BuildingType::AmmoFactory), supply_route(1, 10, BuildingType::Barracks)};
    fake.soldiers = {5, 0, 2};
    fake.ammo_stock = 50;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_EQ(haulers_requested(fake, 10), AiMaxHaulersPerRoute);
    EXPECT_LT(haulers_requested(fake, 20), AiMaxHaulersPerRoute);
}

TEST(AiBrain, WithoutDrySoldiersTheSupplyRouteKeepsItsLengthBasedHaulers) {
    // Given
    test::FakeAiWorld fake;
    fake.idle = AiBuilderReserve + 40;
    fake.route_list = {supply_route(1, 10, BuildingType::Barracks)};
    fake.soldiers = {5, 0, 0};
    fake.ammo_stock = 50;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_LT(haulers_requested(fake, 10), AiMaxHaulersPerRoute);
}

TEST(AiBrain, SendsAScoutToTheNearestUnexploredTileWhileItKnowsNoEnemy) {
    // Given
    test::FakeAiWorld fake;
    fake.armed = {5, 6};
    fake.unknown = {TileCoord{40, 0}, TileCoord{80, 0}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);
    brain.think(Faction, 1.0f);

    // Then: one walk, the goal being still unexplored on the second think
    const auto moves = fake.sent_of<Move>();
    ASSERT_EQ(moves.size(), 1u);
    EXPECT_EQ(moves[0].units, (std::vector<core::EntityId>{6}));
    EXPECT_EQ(moves[0].tile, (TileCoord{40, 0}));
}

TEST(AiBrain, TheScoutGoesOnOnceItsGoalIsExplored) {
    // Given
    test::FakeAiWorld fake;
    fake.armed = {5};
    fake.unknown = {TileCoord{40, 0}, TileCoord{80, 0}};
    AiBrain brain(fake, {});
    brain.think(Faction, 0.0f);

    // When
    fake.unknown = {TileCoord{80, 0}};
    brain.think(Faction, 1.0f);

    // Then
    const auto moves = fake.sent_of<Move>();
    ASSERT_EQ(moves.size(), 2u);
    EXPECT_EQ(moves[1].tile, (TileCoord{80, 0}));
}

TEST(AiBrain, TheScoutGivesUpAGoalItCannotRevealInTime) {
    // Given
    test::FakeAiWorld fake;
    fake.armed = {5};
    fake.unknown = {TileCoord{40, 0}, TileCoord{80, 0}};
    AiBrain brain(fake, {});
    brain.think(Faction, 0.0f);

    // When
    brain.think(Faction, AiScoutTimeout + 1.0f);

    // Then
    const auto moves = fake.sent_of<Move>();
    ASSERT_EQ(moves.size(), 2u);
    EXPECT_EQ(moves[1].tile, (TileCoord{80, 0}));
}

TEST(AiBrain, SendsNoScoutOnceItKnowsAnEnemy) {
    // Given
    test::FakeAiWorld fake;
    fake.armed = {5};
    fake.unknown = {TileCoord{40, 0}};
    fake.target = 9;
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<Move>().empty());
}

TEST(AiBrain, TheScoutIsNotCalledBackHome) {
    // Given: the scout is out exploring, idle far from home, as is another soldier
    test::FakeAiWorld fake;
    fake.armed = {5, 6};
    fake.unknown = {TileCoord{40, 0}};
    fake.far_idle = {5, 6};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then: only soldier 5 walks home
    const auto moves = fake.sent_of<Move>();
    const auto home = std::find_if(moves.begin(), moves.end(),
                                   [](const Move& move) { return move.tile == TileCoord{0, 0}; });
    ASSERT_NE(home, moves.end());
    EXPECT_EQ(home->units, (std::vector<core::EntityId>{5}));
}

TEST(AiBrain, AFacilityTakesOneIdleSoldierWhoseNextAugmentItsStockPaysFor) {
    // Given: soldier 30 needs arm servos (not in stock), 31 and 32 need plating (in stock)
    test::FakeAiWorld fake;
    fake.facilities = {{50, {Augment::DermalPlating, Augment::LegActuators}, 0}};
    fake.augmentable = {{30, Augment::ArmServos}, {31, Augment::DermalPlating}, {32, Augment::DermalPlating}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const std::vector<AugmentUnits> sent = fake.sent_of<AugmentUnits>();
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0].units, std::vector<core::EntityId>{31});
    EXPECT_EQ(sent[0].facility, 50u);
}

TEST(AiBrain, AFacilityWithASoldierOnTheWayTakesNoOther) {
    // Given
    test::FakeAiWorld fake;
    fake.facilities = {{50, {Augment::DermalPlating}, 1}};
    fake.augmentable = {{31, Augment::DermalPlating}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_TRUE(fake.sent_of<AugmentUnits>().empty());
}

TEST(AiBrain, TwoFacilitiesTakeTwoDifferentSoldiers) {
    // Given
    test::FakeAiWorld fake;
    fake.facilities = {{50, {Augment::DermalPlating}, 0}, {51, {Augment::DermalPlating}, 0}};
    fake.augmentable = {{31, Augment::DermalPlating}, {32, Augment::DermalPlating}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    const std::vector<AugmentUnits> sent = fake.sent_of<AugmentUnits>();
    ASSERT_EQ(sent.size(), 2u);
    EXPECT_EQ(sent[0].units, std::vector<core::EntityId>{31});
    EXPECT_EQ(sent[1].units, std::vector<core::EntityId>{32});
}
