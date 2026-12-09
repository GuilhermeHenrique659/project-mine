#include <optional>
#include <gtest/gtest.h>

#include <algorithm>

#include "scene/world/core/ai/ai_tuning.hpp"
#include "scene/world/core/ai/brain/needs.hpp"
#include "support/fake_ai_world.hpp"

namespace {

using world::AiNeed;
using world::AiNeedScore;
using world::BuildingType;
using world::ItemType;

constexpr world::FactionId Faction{2};

// A faction with nothing to lack: every building stands, the goods are stocked, the workers
// fill the jobs, the army is below its cap, there is nothing to attack and the storages are empty.
test::FakeAiWorld satisfied() {
    test::FakeAiWorld fake;
    fake.built = 1;
    for (const ItemType good : {ItemType::IronOre, ItemType::Coal, ItemType::CopperOre, ItemType::Steel,
                                ItemType::Electronics, ItemType::Tool, ItemType::Weapon, ItemType::Ammo}) {
        fake.stock[good] = 1000;
    }
    fake.workforce_value = {10, 10};
    return fake;
}

std::vector<AiNeedScore> needs_of(const test::FakeAiWorld& fake, const world::AiPersonality& personality = {}) {
    return world::ai_needs(fake, Faction, personality, world::ai_priorities(personality));
}

std::optional<AiNeedScore> find_need(const std::vector<AiNeedScore>& needs, AiNeed need) {
    const auto found = std::find_if(needs.begin(), needs.end(), [&](const AiNeedScore& n) { return n.need == need; });
    if (found == needs.end()) { return std::nullopt; }
    return *found;
}

} // namespace

TEST(AiNeeds, AFactionThatLacksNothingAsksForNothing) {
    // Given
    const test::FakeAiWorld fake = satisfied();

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    EXPECT_TRUE(needs.empty());
}

TEST(AiNeeds, JobsBeyondTheWorkersAskForAHouse) {
    // Given
    test::FakeAiWorld fake = satisfied();
    fake.workforce_value = {10, 14};

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Housing);
    EXPECT_EQ(needs[0].type, BuildingType::House);
}

TEST(AiNeeds, APowerMarginBrokenAsksForACoalGenerator) {
    // Given: the generators keep only 10% free, the priority margin is 20%
    test::FakeAiWorld fake = satisfied();
    fake.power_free = 0.1f;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Power);
    EXPECT_EQ(needs[0].type, BuildingType::CoalGenerator);
}

TEST(AiNeeds, ALowOreAsksForAMineOnThatOre) {
    // Given
    test::FakeAiWorld fake = satisfied();
    fake.stock[ItemType::CopperOre] = world::AiLowStock - 1;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Input);
    EXPECT_EQ(needs[0].type, BuildingType::Mine);
    EXPECT_EQ(needs[0].ore, world::TileType::CopperOre);
}

TEST(AiNeeds, ALowIntermediateAsksForAnotherFactoryOnlyOnceOneStands) {
    // Given: steel runs low and a steelworks stands; tools run low and no tool factory stands
    test::FakeAiWorld fake = satisfied();
    fake.stock[ItemType::Steel] = 0;
    fake.stock[ItemType::Tool] = 0;
    fake.built_by_type[BuildingType::ToolFactory] = 0;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then: the steelworks is an input need, the missing tool factory a chain link instead
    const std::optional<AiNeedScore> steel = find_need(needs, AiNeed::Input);
    ASSERT_TRUE(steel.has_value());
    EXPECT_EQ(steel->type, BuildingType::Steelworks);
    const std::optional<AiNeedScore> tools = find_need(needs, AiNeed::ChainLink);
    ASSERT_TRUE(tools.has_value());
    EXPECT_EQ(tools->type, BuildingType::ToolFactory);
    EXPECT_EQ(needs.size(), 2u);
}

TEST(AiNeeds, OnlyTheFirstMissingLinkOfEachChainIsAsked) {
    // Given: no electronics factory, so everything after it is missing too; no refinery nor pump
    test::FakeAiWorld fake = satisfied();
    for (const BuildingType type : {BuildingType::ElectronicFactory, BuildingType::ToolFactory,
                                    BuildingType::WeaponFactory, BuildingType::Barracks,
                                    BuildingType::OilPump, BuildingType::Refinery}) {
        fake.built_by_type[type] = 0;
    }

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    std::vector<BuildingType> links;
    for (const AiNeedScore& need : needs) {
        if (need.need == AiNeed::ChainLink) {
            links.push_back(need.type);
        }
    }
    EXPECT_EQ(links, (std::vector<BuildingType>{BuildingType::ElectronicFactory, BuildingType::OilPump}));
}

TEST(AiNeeds, OnceTheVehicleFactoryStandsTheAugmentationFacilityIsTheNextLink) {
    // Given: the whole arms chain built but the facility
    test::FakeAiWorld fake = satisfied();
    fake.built_by_type[BuildingType::AugmentationFacility] = 0;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    const std::optional<AiNeedScore> link = find_need(needs, AiNeed::ChainLink);
    ASSERT_TRUE(link.has_value());
    EXPECT_EQ(link->type, BuildingType::AugmentationFacility);
}

TEST(AiNeeds, ASaturatedArmyWithWeaponsAndAmmoAsksForABarracks) {
    // Given: one barracks, its cap reached, weapons and ammo in stock
    test::FakeAiWorld fake = satisfied();
    const world::AiPriorities priorities = world::ai_priorities({});
    fake.soldiers.total = priorities.army_per_barracks;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Military);
    EXPECT_EQ(needs[0].type, BuildingType::Barracks);

    // And: nothing to arm them with, or room left under the cap, asks for nothing
    fake.stock[ItemType::Weapon] = 0;
    EXPECT_TRUE(needs_of(fake).empty());
    fake.stock[ItemType::Weapon] = 1000;
    fake.soldiers.total = priorities.army_per_barracks - 1;
    EXPECT_TRUE(needs_of(fake).empty());
}

TEST(AiNeeds, AnArmyWithAFarAttackTargetAsksForAnOutpostAheadOfTheEconomy) {
    // Given
    test::FakeAiWorld fake = satisfied();
    fake.target = 9;
    fake.building_tiles[9] = {100, 100};
    fake.supply_distance_value = world::AiOutpostDistance + 1;
    fake.soldiers.total = 1;
    fake.stock[ItemType::IronOre] = 0;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    const std::optional<AiNeedScore> far = find_need(needs, AiNeed::Supply);
    ASSERT_TRUE(far.has_value());
    EXPECT_EQ(far->type, BuildingType::StorageOutpost);
    const std::optional<AiNeedScore> input = find_need(needs, AiNeed::Input);
    ASSERT_TRUE(input.has_value());
    EXPECT_GT(far->score, input->score);

    // And: a near target, or no army to supply, asks for none
    fake.supply_distance_value = world::AiOutpostDistance;
    EXPECT_FALSE(find_need(needs_of(fake), AiNeed::Supply).has_value());
    fake.supply_distance_value = world::AiOutpostDistance + 1;
    fake.soldiers.total = 0;
    EXPECT_FALSE(find_need(needs_of(fake), AiNeed::Supply).has_value());
}

TEST(AiNeeds, StoragesFillingUpAskForAnotherStorage) {
    // Given
    test::FakeAiWorld fake = satisfied();
    fake.storage_fill_value = world::AiStorageFullShare;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Storage);
    EXPECT_EQ(needs[0].type, BuildingType::Storage);

    // And
    fake.storage_fill_value = world::AiStorageFullShare - 0.1f;
    EXPECT_TRUE(needs_of(fake).empty());
}

TEST(AiNeeds, NeedsComeHighestScoreFirst) {
    // Given: housing, power and storage all ask
    test::FakeAiWorld fake = satisfied();
    fake.workforce_value = {10, 14};
    fake.power_free = 0.0f;
    fake.storage_fill_value = 1.0f;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 3u);
    EXPECT_EQ(needs[0].need, AiNeed::Housing);
    EXPECT_EQ(needs[1].need, AiNeed::Power);
    EXPECT_EQ(needs[2].need, AiNeed::Storage);
}

TEST(AiNeeds, AHouseOutranksAnyWorkplaceEvenForTheMostAggressiveAI) {
    // Given: the most aggressive, least cautious AI that needs everything at once
    test::FakeAiWorld fake = satisfied();
    fake.workforce_value = {10, 14};
    fake.built_by_type[BuildingType::Steelworks] = 0;
    fake.stock[ItemType::IronOre] = 0;
    fake.target = 9;
    fake.building_tiles[9] = {100, 100};
    fake.supply_distance_value = 500;
    world::AiPersonality personality;
    personality.aggressiveness = 1.0f;
    personality.conservativeness = 0.0f;
    fake.soldiers.total = world::ai_priorities(personality).army_per_barracks;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake, personality);

    // Then
    // (the outpost takes no workers, so it may come before the house)
    const auto first_workplace = std::find_if(needs.begin(), needs.end(),
                                              [](const AiNeedScore& n) { return n.need != AiNeed::Supply; });
    ASSERT_GE(needs.size(), 4u);
    EXPECT_EQ(first_workplace->need, AiNeed::Housing);
    EXPECT_TRUE(find_need(needs, AiNeed::Military).has_value());
}

TEST(AiNeeds, AggressivenessRaisesTheMilitaryNeed) {
    // Given
    test::FakeAiWorld fake = satisfied();
    world::AiPersonality peaceful;
    peaceful.aggressiveness = 0.2f;
    world::AiPersonality warlike;
    warlike.aggressiveness = 0.9f;
    fake.soldiers.total = 1000;

    // When
    const std::optional<AiNeedScore> low = find_need(needs_of(fake, peaceful), AiNeed::Military);
    const std::optional<AiNeedScore> high = find_need(needs_of(fake, warlike), AiNeed::Military);

    // Then
    ASSERT_TRUE(low.has_value());
    ASSERT_TRUE(high.has_value());
    EXPECT_GT(high->score, low->score);
}

TEST(AiNeeds, ATypeTheCatalogueDoesNotBuildIsLeftOut) {
    // Given: the next chain link is the steelworks, which the catalogue lacks
    test::FakeAiWorld fake = satisfied();
    fake.built_by_type[BuildingType::Steelworks] = 0;
    fake.unbuildable = {BuildingType::Steelworks};

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    EXPECT_FALSE(find_need(needs, AiNeed::ChainLink).has_value());
}

TEST(AiNeeds, APowerDeficitOutranksHousingEvenForTheLeastCautiousAIWithTheMostHousingPressure) {
    // Given: jobs far beyond the workers and the consumers beyond the generators
    test::FakeAiWorld fake = satisfied();
    fake.workforce_value = {10, 100};
    fake.deficit = true;
    world::AiPersonality personality;
    personality.conservativeness = 0.0f;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake, personality);

    // Then
    ASSERT_GE(needs.size(), 2u);
    EXPECT_EQ(needs[0].need, AiNeed::Power);
    EXPECT_EQ(needs[0].type, BuildingType::CoalGenerator);
    EXPECT_TRUE(find_need(needs, AiNeed::Housing).has_value());
}

TEST(AiNeeds, DrySoldiersWithLowAmmoAskForAnotherAmmoFactory) {
    // Given: soldiers dry, an Ammo Factory standing, the ammo stock low
    test::FakeAiWorld fake = satisfied();
    fake.soldiers.dry = 3;
    fake.stock[ItemType::Ammo] = world::AiLowStock - 1;

    // When
    const std::vector<AiNeedScore> needs = needs_of(fake);

    // Then
    ASSERT_EQ(needs.size(), 1u);
    EXPECT_EQ(needs[0].need, AiNeed::Input);
    EXPECT_EQ(needs[0].type, BuildingType::AmmoFactory);

    // And: with no dry soldier, or with the stock high, it asks for nothing
    fake.soldiers.dry = 0;
    EXPECT_TRUE(needs_of(fake).empty());
    fake.soldiers.dry = 3;
    fake.stock[ItemType::Ammo] = world::AiLowStock;
    EXPECT_TRUE(needs_of(fake).empty());
}
