#include <gtest/gtest.h>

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

    // Then
    EXPECT_TRUE(fake.sent_of<Build>().empty());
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
    EXPECT_FALSE(priorities.early_barracks);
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
    EXPECT_TRUE(bold.early_barracks);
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

TEST(AiBrain, AnAggressiveAiBuildsTheBarracksBeforeTheWeaponFactory) {
    // Given
    const std::vector<AiBuildStep> order{{BuildingType::WeaponFactory, std::nullopt},
                                         {BuildingType::AmmoFactory, std::nullopt},
                                         {BuildingType::Barracks, std::nullopt}};

    // When
    const auto early = personal_build_order(order, ai_priorities(personality_of(1.0f, 0.5f)));
    const auto neutral = personal_build_order(order, ai_priorities(AiPersonality{}));

    // Then
    EXPECT_EQ(early[0].type, BuildingType::Barracks);
    EXPECT_EQ(early[1].type, BuildingType::WeaponFactory);
    EXPECT_EQ(early[2].type, BuildingType::AmmoFactory);
    EXPECT_EQ(neutral[0].type, BuildingType::WeaponFactory);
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
