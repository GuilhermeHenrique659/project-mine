#pragma once

#include <cstddef>
#include <string>

#include "core/registry.hpp"
#include "scene/world/core/drive/wheeled_drive.hpp"
#include "scene/world/core/isometric.hpp"

namespace world {

// Archetype name of a cargo truck in the entity factory and in saves.
inline constexpr const char* CargoTruckArchetype = "cargo_truck";

inline constexpr std::size_t CargoTruckSeats = 2;
inline constexpr float CargoTruckSpeed = 16.0f;
// How it handles (a WheeledDrive): faster than the tank on the straight, quick to brake;
// axles a tile apart and wheels turning 35 degrees give it a tightest turn of about 1.4
// tiles, so it rounds a corner instead of pivoting and backs up to turn round. Its tyres
// hold 40 tiles/s^2 sideways: at full speed its tightest arc opens to about 6.4 tiles.
inline constexpr WheeledDriveSpec CargoTruckDrive{CargoTruckSpeed, 6.0f, 6.0f, 12.0f,
                                                  1.0f, 0.61f, 2.5f, 40.0f};
inline constexpr int CargoTruckHealth = 200;
// Its fuel tank: Fuel it holds and burns per tile driven.
inline constexpr int CargoTruckFuelCapacity = 200;
inline constexpr float CargoTruckFuelPerTile = 0.2f;
// Its body is about 2.5 m (1.25 tiles) wide: it reaches 0.75 tiles around its centre.
inline constexpr float CargoTruckBodyRadius = 0.75f;
inline constexpr std::size_t CargoTruckInventorySlots = 30;

// A cargo truck: a vehicle (see spawn_vehicle) of CargoTruckSeats seats and
// CargoTruckInventorySlots slots of any solid cargo, on wheels (a Drive whose strategy is
// a WheeledDrive of CargoTruckDrive).
core::EntityId spawn_cargo_truck(core::Registry& registry, std::string label, WorldPoint position);

} // namespace world
