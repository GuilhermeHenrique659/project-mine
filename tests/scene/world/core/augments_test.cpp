#include <gtest/gtest.h>

#include "core/registry.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/entities/soldier.hpp"

TEST(Augments, EachInstallRaisesTheLevelFromHumanUpToSynthetic) {
    // Given
    core::Registry registry;
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    const auto& skills = *registry.get<world::PassiveSkills>(soldier);
    std::vector<world::AugmentLevel> levels{world::augment_level(skills)};

    // When: always the next augment, until none is left
    while (const auto next = world::next_augment(skills)) {
        world::install_augment(registry, soldier, *next);
        levels.push_back(world::augment_level(skills));
    }

    // Then
    const std::vector<world::AugmentLevel> expected{
        world::AugmentLevel::Human, world::AugmentLevel::Augmented, world::AugmentLevel::Enhanced,
        world::AugmentLevel::Cyborg, world::AugmentLevel::Synthetic};
    EXPECT_EQ(levels, expected);
    EXPECT_STREQ(world::to_string(world::augment_level(skills)), "Synthetic");
}

TEST(Augments, AugmentsAreInstalledInOrderPlatingLegsEyesArms) {
    // Given
    core::Registry registry;
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    const auto& skills = *registry.get<world::PassiveSkills>(soldier);

    // When
    std::vector<world::Augment> order;
    while (const auto next = world::next_augment(skills)) {
        order.push_back(*next);
        world::install_augment(registry, soldier, *next);
    }

    // Then
    const std::vector<world::Augment> expected{world::Augment::DermalPlating, world::Augment::LegActuators,
                                               world::Augment::OcularImplant, world::Augment::ArmServos};
    EXPECT_EQ(order, expected);
}

TEST(Augments, InstallingTheSameAugmentTwiceIsRefused) {
    // Given
    core::Registry registry;
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    world::install_augment(registry, soldier, world::Augment::OcularImplant);

    // When
    const bool installed = world::install_augment(registry, soldier, world::Augment::OcularImplant);

    // Then
    EXPECT_FALSE(installed);
    EXPECT_EQ(world::augment_level(*registry.get<world::PassiveSkills>(soldier)),
              world::AugmentLevel::Augmented);
}

TEST(Augments, DermalPlatingRaisesMaxHealthByHalfAndKeepsTheDamageTaken) {
    // Given: a wounded soldier, 30 of its 100 health lost
    core::Registry registry;
    const core::EntityId soldier = world::spawn_soldier(registry, "Soldier", {0.5f, 0.5f});
    registry.get<world::Health>(soldier)->current = 70;

    // When
    world::install_augment(registry, soldier, world::Augment::DermalPlating);

    // Then
    const auto& health = *registry.get<world::Health>(soldier);
    EXPECT_EQ(health.max, 150);
    EXPECT_EQ(health.current, 120);
}

TEST(Augments, EveryAugmentIsFoundByItsSkillName) {
    for (int i = 0; i <= static_cast<int>(world::LastAugment); ++i) {
        // Given
        const auto augment = static_cast<world::Augment>(i);

        // When
        const auto found = world::find_augment(world::augment_spec(augment).skill.name);

        // Then
        EXPECT_EQ(found, augment);
    }
    EXPECT_FALSE(world::find_augment("Tough"));
}
