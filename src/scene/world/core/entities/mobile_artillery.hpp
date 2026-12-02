#pragma once

#include <cstddef>
#include <string>

#include "core/registry.hpp"
#include "scene/world/core/drive/wheeled_drive.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

// Archetype name of a mobile artillery in the entity factory and in saves.
inline constexpr const char* MobileArtilleryArchetype = "mobile_artillery";

inline constexpr std::size_t MobileArtillerySeats = 4;
inline constexpr float MobileArtillerySpeed = 9.0f;
// How it handles (a WheeledDrive): heavy and slow to get going, a long wheelbase and
// 30 degrees of lock give it a tightest turn of about 2.4 tiles, opening to about 5.4 at
// full speed (15 tiles/s^2 of grip).
inline constexpr WheeledDriveSpec MobileArtilleryDrive{MobileArtillerySpeed, 4.0f, 3.0f, 8.0f,
                                                       1.4f, 0.52f, 2.0f, 15.0f};
inline constexpr int MobileArtilleryHealth = 250;
// Its fuel tank: Fuel it holds and burns per tile driven.
inline constexpr int MobileArtilleryFuelCapacity = 300;
inline constexpr float MobileArtilleryFuelPerTile = 0.5f;
// Its body is about 2.5 m (1.25 tiles) wide: it reaches 0.75 tiles around its centre.
inline constexpr float MobileArtilleryBodyRadius = 0.75f;
inline constexpr std::size_t MobileArtilleryInventorySlots = 10;
// Its gun: 20 tiles but nothing within 6, 60 damage to everything within 2 tiles of the
// target, one shell every 6 s, semi-automatic, 50%, fired only while standing still.
inline constexpr WeaponStats ArtilleryGun{20.0f, 60, 6.0f, FireMode::SemiAutomatic, 0.5f,
                                          6.0f, 2.0f, true};

// A mobile artillery: a vehicle (see spawn_vehicle) of MobileArtillerySeats seats on
// wheels (a Drive whose strategy is a WheeledDrive of MobileArtilleryDrive), with a
// Shooter and the ArtilleryGun mounted (it fires with the Ammo in its own inventory, while
// crewed).
core::EntityId spawn_mobile_artillery(core::Registry& registry, std::string label,
                                      WorldPoint position);

} // namespace world
