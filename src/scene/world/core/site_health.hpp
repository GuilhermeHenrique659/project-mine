#pragma once

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"

namespace world {

// Share of its maximum health a construction site starts with; the rest it gains as the
// work advances.
inline constexpr float SiteStartHealthShare = 0.1f;

// The health a site of `max` hit points starts with (at least 1).
int site_start_health(int max);

// The health a site of `max` hit points has gained after `progress` of `effort` work, on
// top of its start; `max` once the work is done.
int site_health_gain(int max, float progress, float effort);

// What a site's health is when nothing was damaged: its start plus what its progress gained.
int site_health_for(const Health& health, const ConstructionSite& site);

// Raises the health of `id` for the work that took its site from `from` to `to`; damage
// taken so far is kept and the health stops at its max. Nothing for an entity without Health.
void grow_site_health(core::Registry& registry, core::EntityId id, float from, float to);

} // namespace world
