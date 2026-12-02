#include <gtest/gtest.h>

#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/path_follower.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/worker.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/systems/guard_system.hpp"

namespace {

constexpr world::FactionId Rival{2};

struct Fixture {
    core::Registry registry;
    world::GuardSystem system{registry};

    // A soldier of `faction` on (x, 0.5), with a weapon and ammo when `armed`.
    core::EntityId soldier(float x, world::FactionId faction, bool armed = true) {
        const core::EntityId id = world::spawn_soldier(registry, "Soldier", {x, 0.5f});
        world::set_owner(registry, id, faction);
        if (armed) {
            auto& inventory = *registry.get<world::SolidInventory>(id);
            inventory.add(world::items::Weapon, 1);
            inventory.add(world::items::Ammo, 50);
        }
        return id;
    }

    core::EntityId player(float x) {
        const core::EntityId id = world::spawn_character(registry, "Player", {x, 0.5f});
        registry.add(id, world::PlayerControlled{});
        world::set_owner(registry, id, world::PlayerFaction);
        return id;
    }

    core::EntityId target_of(core::EntityId id) const {
        const auto* order = registry.get<world::AttackOrder>(id);
        return order == nullptr ? 0 : order->target;
    }

    void guard() { system.update(world::GuardInterval); }
};

} // namespace

TEST(GuardSystem, AnIdleArmedSoldierAttacksTheNearestEnemyInRangeThePlayerIncluded) {
    // Given: a rival soldier, the player 4 tiles away and a player soldier 5 tiles away
    Fixture f;
    const core::EntityId guard = f.soldier(0.5f, Rival);
    const core::EntityId player = f.player(4.5f);
    f.soldier(5.5f, world::PlayerFaction);

    // When
    f.guard();

    // Then
    ASSERT_EQ(f.target_of(guard), player);
    EXPECT_FALSE(f.registry.get<world::AttackOrder>(guard)->chase);
}

TEST(GuardSystem, NeitherItsOwnFactionNorUnownedUnitsAreAttacked) {
    // Given: a friend and an unowned worker beside the soldier
    Fixture f;
    const core::EntityId guard = f.soldier(0.5f, Rival);
    f.soldier(2.5f, Rival);
    world::spawn_worker(f.registry, "Worker", {1.5f, 0.5f});

    // When
    f.guard();

    // Then
    EXPECT_EQ(f.target_of(guard), 0u);
}

TEST(GuardSystem, AnEnemyBeyondWeaponRangeIsLeftAlone) {
    // Given: the player 10 tiles away (a gun reaches 6)
    Fixture f;
    const core::EntityId guard = f.soldier(0.5f, Rival);
    f.player(10.5f);

    // When
    f.guard();

    // Then
    EXPECT_EQ(f.target_of(guard), 0u);
}

TEST(GuardSystem, AnUnarmedSoldierOrOneWalkingOnAnOrderDoesNotEngage) {
    // Given: an unarmed rival soldier and an armed one walking somewhere, both beside the player
    Fixture f;
    const core::EntityId unarmed = f.soldier(0.5f, Rival, false);
    const core::EntityId walking = f.soldier(1.5f, Rival);
    f.registry.add(walking, world::PathFollower{{{1, 0}, {9, 0}}});
    f.player(3.5f);

    // When
    f.guard();

    // Then
    EXPECT_EQ(f.target_of(unarmed), 0u);
    EXPECT_EQ(f.target_of(walking), 0u);
}

TEST(GuardSystem, NothingIsEngagedBeforeTheGuardInterval) {
    // Given
    Fixture f;
    const core::EntityId guard = f.soldier(0.5f, Rival);
    f.player(3.5f);

    // When
    f.system.update(world::GuardInterval / 2.0f);

    // Then
    EXPECT_EQ(f.target_of(guard), 0u);
}
