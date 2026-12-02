#include "scene/world/core/aiming.hpp"
#include "scene/world/core/entities/vehicle.hpp"

#include <cmath>
#include <numbers>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/shoot_system.hpp"
#include "scene/world/core/targeting.hpp"

namespace world {

namespace {

// How far a pellet advances between two checks for a building, in tiles: small enough not
// to skip the corner of a tile.
constexpr float BuildingStep = 0.05f;

// Whether a pellet fired by `shooter` stops at `id`.
bool can_hit(const core::Registry& registry, core::EntityId shooter, core::EntityId id) {
    if (id == shooter || !registry.has<Health>(id) || registry.has<Passenger>(id)) {
        return false;
    }
    if (const Dodger* dodger = registry.get<Dodger>(id); dodger != nullptr && is_dodging(*dodger)) {
        return false;
    }
    const bool ally = owner_of(registry, shooter) != NoFaction && same_faction(registry, shooter, id);
    return !ally || registry.has<TrainingTarget>(id);
}

WorldPoint rotated(WorldPoint vector, float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {vector.x * c - vector.y * s, vector.x * s + vector.y * c};
}

WorldPoint along(WorldPoint from, WorldPoint direction, float distance) {
    return {from.x + direction.x * distance, from.y + direction.y * distance};
}

// One straight pellet from `from` along the unit vector `direction`.
Pellet trace(const core::Registry& registry, core::EntityId shooter, WorldPoint from,
             WorldPoint direction, float range) {
    // The nearest character or vehicle the line passes close enough to.
    float nearest = range;
    core::EntityId target = 0;
    for (const core::Entity& entity : registry.entities()) {
        const core::EntityId id = entity.id;
        const auto* at = registry.get<Position>(id);
        if (at == nullptr || registry.has<Building>(id) || !can_hit(registry, shooter, id)) {
            continue;
        }
        const WorldPoint offset{at->point.x - from.x, at->point.y - from.y};
        const float ahead = offset.x * direction.x + offset.y * direction.y;
        const float aside = std::abs(offset.x * direction.y - offset.y * direction.x);
        // A vehicle is hit anywhere on its hull, a character within ShotHitRadius.
        const float radius = std::max(ShotHitRadius, body_radius_of(registry, id, 0.0f));
        if (ahead < 0.0f || aside > radius) {
            continue;
        }
        // Where the line enters the body's circle.
        const float entry = std::max(0.0f, ahead - std::sqrt(radius * radius - aside * aside));
        if (entry < nearest) {
            nearest = entry;
            target = id;
        }
    }
    // A building on the way, before that body, stops the pellet first.
    for (float travelled = 0.0f; travelled < nearest; travelled += BuildingStep) {
        const WorldPoint point = along(from, direction, travelled);
        const core::EntityId building = building_at(registry, tile_containing(point));
        if (building != 0 && can_hit(registry, shooter, building)) {
            return {point, building};
        }
    }
    return {along(from, direction, nearest), target};
}

} // namespace

std::optional<AimedWeaponStats> aimed_weapon_of(const core::Registry& registry,
                                                core::EntityId shooter) {
    if (const auto* loadout = registry.get<Loadout>(shooter)) {
        return aimed_weapon_stats(loadout->equipped);
    }
    const auto* mounted = registry.get<MountedWeapon>(shooter);
    if (mounted == nullptr || mounted->stats.blast_radius > 0.0f) {
        return std::nullopt;
    }
    return AimedWeaponStats{mounted->stats.range, mounted->stats.damage, mounted->stats.cooldown, 1,
                            0.0f};
}

std::optional<BlastPreview> blast_preview(const core::Registry& registry, core::EntityId shooter,
                                          WorldPoint aim) {
    const auto weapon = weapon_of(registry, shooter);
    const auto* from = registry.get<Position>(shooter);
    if (!weapon || weapon->blast_radius <= 0.0f || from == nullptr) {
        return std::nullopt;
    }
    BlastPreview blast{aim, weapon->blast_radius, false, {}};
    const core::EntityId target = shootable_at(registry, tile_containing(aim), shooter);
    if (const auto* at = registry.get<Position>(target)) {
        blast.centre = at->point;
        const float away = distance(from->point, at->point);
        blast.fires = away <= weapon->range && away >= weapon->min_range;
    }
    blast.caught = in_blast(registry, blast.centre, blast.radius, shooter);
    return blast;
}

std::vector<core::EntityId> in_blast(const core::Registry& registry, WorldPoint impact,
                                     float radius, core::EntityId shooter) {
    std::vector<core::EntityId> caught;
    for (const core::Entity& entity : registry.entities()) {
        const auto* at = registry.get<Position>(entity.id);
        if (entity.id == shooter || at == nullptr || !registry.has<Health>(entity.id) ||
            registry.has<Passenger>(entity.id) || distance(at->point, impact) > radius) {
            continue;
        }
        caught.push_back(entity.id);
    }
    return caught;
}

std::vector<Pellet> trace_pellets(const core::Registry& registry, core::EntityId shooter,
                                  WorldPoint direction, const AimedWeaponStats& weapon) {
    const auto* position = registry.get<Position>(shooter);
    const float magnitude = length(direction);
    if (position == nullptr || magnitude <= 0.0f || weapon.pellets <= 0) {
        return {};
    }
    const WorldPoint aim{direction.x / magnitude, direction.y / magnitude};
    const float spread = weapon.spread_degrees * std::numbers::pi_v<float> / 180.0f;
    std::vector<Pellet> pellets;
    for (int i = 0; i < weapon.pellets; ++i) {
        // Evenly over the cone, edge to edge; a single pellet flies straight.
        const float offset =
            weapon.pellets == 1 ? 0.0f
                                : -spread / 2.0f + spread * static_cast<float>(i) /
                                                       static_cast<float>(weapon.pellets - 1);
        pellets.push_back(trace(registry, shooter, position->point, rotated(aim, offset),
                                weapon.range));
    }
    return pellets;
}

} // namespace world
