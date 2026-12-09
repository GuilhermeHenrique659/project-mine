#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/entities/player.hpp"
#include "scene/world/core/entities/unit.hpp"
#include "scene/world/core/entities/character.hpp"

namespace {

world::PassiveSkill skill(std::string name, std::vector<world::AttributeModifier> modifiers) {
    return world::PassiveSkill{std::move(name), std::move(modifiers)};
}

} // namespace

TEST(PassiveSkills, CharactersAndUnitsSpawnWithNoSkills) {
    // Given
    core::Registry registry;

    // When
    const core::EntityId character = world::spawn_character(registry, "Player", {0.0f, 0.0f});
    const core::EntityId unit = world::spawn_unit(registry, "Unit", {1.0f, 0.0f});

    // Then
    for (const core::EntityId id : {character, unit}) {
        const world::PassiveSkills* skills = registry.get<world::PassiveSkills>(id);
        ASSERT_NE(skills, nullptr);
        EXPECT_TRUE(skills->skills().empty());
    }
}

TEST(PassiveSkills, HoldsSeveralSkillsButRefusesASecondWithTheSameName) {
    // Given
    world::PassiveSkills skills;
    skills.add(skill("Tough", {{world::Attribute::MaxHealth, world::ModifierKind::Flat, 20.0f}}));
    skills.add(skill("Swift", {{world::Attribute::MoveSpeed, world::ModifierKind::Percent, 0.1f}}));

    // When
    const bool added =
        skills.add(skill("Tough", {{world::Attribute::MaxHealth, world::ModifierKind::Flat, 99.0f}}));

    // Then
    EXPECT_FALSE(added);
    EXPECT_EQ(skills.skills().size(), 2u);
    EXPECT_FLOAT_EQ(world::modified(skills, world::Attribute::MaxHealth, 100.0f), 120.0f);
}

TEST(PassiveSkills, RemovingASkillDropsItsModifiers) {
    // Given
    world::PassiveSkills skills;
    skills.add(skill("Tough", {{world::Attribute::MaxHealth, world::ModifierKind::Flat, 20.0f}}));

    // When
    const bool removed = skills.remove("Tough");
    const bool removed_again = skills.remove("Tough");

    // Then
    EXPECT_TRUE(removed);
    EXPECT_FALSE(removed_again);
    EXPECT_FALSE(skills.has("Tough"));
    EXPECT_FLOAT_EQ(world::modified(skills, world::Attribute::MaxHealth, 100.0f), 100.0f);
}

TEST(PassiveSkills, FlatBonusesOfAllSkillsAddBeforePercentBonusesScale) {
    // Given
    world::PassiveSkills skills;
    skills.add(skill("Tough", {{world::Attribute::MaxHealth, world::ModifierKind::Flat, 20.0f},
                               {world::Attribute::MaxHealth, world::ModifierKind::Percent, 0.1f}}));
    skills.add(skill("Veteran", {{world::Attribute::MaxHealth, world::ModifierKind::Flat, 30.0f},
                                 {world::Attribute::MaxHealth, world::ModifierKind::Percent, 0.4f},
                                 {world::Attribute::Damage, world::ModifierKind::Flat, 5.0f}}));

    // When
    const float health = world::modified(skills, world::Attribute::MaxHealth, 100.0f);
    const float speed = world::modified(skills, world::Attribute::MoveSpeed, 4.0f);

    // Then
    EXPECT_FLOAT_EQ(health, (100.0f + 20.0f + 30.0f) * 1.5f);
    EXPECT_FLOAT_EQ(speed, 4.0f);
}

TEST(PassiveSkills, PenaltiesNeverTakeAnAttributeBelowZero) {
    // Given
    world::PassiveSkills skills;
    skills.add(skill("Wounded", {{world::Attribute::MoveSpeed, world::ModifierKind::Flat, -10.0f}}));
    skills.add(skill("Slowed", {{world::Attribute::Accuracy, world::ModifierKind::Percent, -2.0f}}));

    // When
    const float speed = world::modified(skills, world::Attribute::MoveSpeed, 4.0f);
    const float accuracy = world::modified(skills, world::Attribute::Accuracy, 0.6f);

    // Then
    EXPECT_FLOAT_EQ(speed, 0.0f);
    EXPECT_FLOAT_EQ(accuracy, 0.0f);
}

TEST(PassiveSkills, AttributeOfAnEntityAppliesItsSkillsOrKeepsTheBaseWithoutThem) {
    // Given
    core::Registry registry;
    const core::EntityId skilled = world::spawn_unit(registry, "Unit", {0.0f, 0.0f});
    registry.get<world::PassiveSkills>(skilled)->add(
        skill("Builder", {{world::Attribute::BuildRate, world::ModifierKind::Percent, 0.5f}}));
    const core::EntityId plain = registry.create("Rock");

    // When
    const float skilled_rate = world::attribute_of(registry, skilled, world::Attribute::BuildRate, 10.0f);
    const float plain_rate = world::attribute_of(registry, plain, world::Attribute::BuildRate, 10.0f);

    // Then
    EXPECT_FLOAT_EQ(skilled_rate, 15.0f);
    EXPECT_FLOAT_EQ(plain_rate, 10.0f);
}
