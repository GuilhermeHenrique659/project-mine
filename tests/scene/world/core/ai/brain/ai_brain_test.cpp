#include <gtest/gtest.h>

#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/brain/ai_brain.hpp"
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
    fake.soldiers = {AiArmySize - 1, 0};
    fake.barracks = {{10, 5}, {11, 5}, {12, 5}};
    AiBrain brain(fake, {});

    // When
    brain.think(Faction, 0.0f);

    // Then
    EXPECT_EQ(fake.sent_of<Recruit>().size(), 1u);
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
