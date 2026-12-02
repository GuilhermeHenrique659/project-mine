#pragma once

#include <cstddef>
#include <string>

#include "core/registry.hpp"
#include "scene/world/core/drive/tracked_drive.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/items/item.hpp"

namespace world {

// Archetype name of a battle tank in the entity factory and in saves.
inline constexpr const char* BattleTankArchetype = "battle_tank";

inline constexpr std::size_t BattleTankSeats = 6;
inline constexpr float BattleTankSpeed = 12.0f;
// How the tank's two tracks handle (its drive strategy is a TrackedDrive): BattleTankSpeed at most, slow to
// get going, quicker to brake; the wide gauge keeps its pivot to about 2.6 s a full turn.
// Its turn follows the tracks within about a tenth of a second and, let go of the
// steering, the pivot grinds to a halt in about 0.1 s (a full-rate pivot stops about 20
// degrees further on) while its momentum still brakes slowly. It only ever moves where
// the hull points (no drift).
inline constexpr TrackedDriveSpec BattleTankDrive{BattleTankSpeed, 4.0f, 10.0f, 10.0f, 12.0f,
                                                  120.0f};
inline constexpr int BattleTankHealth = 400;
// Its fuel tank: Fuel it holds and burns per tile driven.
inline constexpr int BattleTankFuelCapacity = 300;
inline constexpr float BattleTankFuelPerTile = 0.5f;
// Its hull is about 3.6 m (1.8 tiles) wide: the body reaches 1 tile around its centre.
inline constexpr float BattleTankBodyRadius = 1.0f;
inline constexpr std::size_t BattleTankInventorySlots = 10;
// The tank's cannon: 8 tiles, 50 damage, one shell every 2 s, semi-automatic, 60%.
inline constexpr WeaponStats TankCannon{8.0f, 50, 2.0f, FireMode::SemiAutomatic, 0.6f};

// A battle tank: a vehicle (see spawn_vehicle) of BattleTankSeats seats, with a Drive whose strategy is a TrackedDrive of BattleTankDrive (it moves
// on two tracks, with momentum, instead of walking), a Shooter and the TankCannon mounted (it fires with the Ammo in its
// own inventory, while crewed).
core::EntityId spawn_battle_tank(core::Registry& registry, std::string label, WorldPoint position);

} // namespace world
