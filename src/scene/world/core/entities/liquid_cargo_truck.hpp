#pragma once

#include <cstddef>
#include <string>

#include "core/registry.hpp"
#include "scene/world/core/drive/wheeled_drive.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Archetype name of a liquid cargo truck in the entity factory and in saves.
inline constexpr const char* LiquidCargoTruckArchetype = "liquid_cargo_truck";

inline constexpr std::size_t LiquidCargoTruckSeats = 2;
inline constexpr float LiquidCargoTruckSpeed = 15.0f;
// Handles like the cargo truck (a WheeledDrive), a little slower and longer with its load
// sloshing in the tank: a tightest turn of about 1.6 tiles, opening to about 6.4 at full
// speed (35 tiles/s^2 of grip).
inline constexpr WheeledDriveSpec LiquidCargoTruckDrive{LiquidCargoTruckSpeed, 5.0f, 5.0f, 11.0f,
                                                        1.1f, 0.61f, 2.5f, 35.0f};
inline constexpr int LiquidCargoTruckHealth = 200;
// Its fuel tank: Fuel it holds and burns per tile driven.
inline constexpr int LiquidCargoTruckFuelCapacity = 200;
inline constexpr float LiquidCargoTruckFuelPerTile = 0.2f;
// Its body is about 2.5 m (1.25 tiles) wide: it reaches 0.75 tiles around its centre.
inline constexpr float LiquidCargoTruckBodyRadius = 0.75f;
// Its tank: any one liquid at a time (Fuel, Oil...).
inline constexpr int LiquidCargoTruckCapacity = 3000;

// A liquid cargo truck: a vehicle (see spawn_vehicle) of LiquidCargoTruckSeats seats with
// no solid slots and a LiquidInventory of one LiquidCargoTruckCapacity tank, on wheels (a
// Drive whose strategy is a WheeledDrive of LiquidCargoTruckDrive).
core::EntityId spawn_liquid_cargo_truck(core::Registry& registry, std::string label,
                                        WorldPoint position);

} // namespace world
