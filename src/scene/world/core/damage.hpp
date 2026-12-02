#pragma once

#include "core/entity.hpp"
#include "core/registry.hpp"

namespace world {

// Takes `amount` from the target's Health, destroying it at 0 (a TrainingTarget is restored
// to MaxHealth instead). Nothing for an entity without Health or in the middle of a dodge
// (see Dodger). Every shot's damage goes through here.
void apply_damage(core::Registry& registry, core::EntityId target, int amount);

} // namespace world
