#pragma once

#include "core/entity.hpp"
#include "core/registry.hpp"

namespace world {

// Takes `amount` from the target's Health, destroying it at 0 (a TrainingTarget is restored
// to MaxHealth instead). Nothing for an entity without Health or in the middle of a dodge
// (see Dodger). Every shot's damage goes through here.
void apply_damage(core::Registry& registry, core::EntityId target, int amount);

// The damage a shot of `shooter` deals with a weapon of `base` damage: Attribute::Damage after
// its passive skills (Arm Servos), rounded.
int shot_damage(const core::Registry& registry, core::EntityId shooter, int base);

} // namespace world
