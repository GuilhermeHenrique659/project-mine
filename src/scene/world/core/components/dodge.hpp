#pragma once

#include "scene/world/core/isometric.hpp"

namespace world {

// A dodge dashes DodgeDistance tiles in DodgeDuration seconds; the next one is possible as
// soon as it ends.
inline constexpr float DodgeDistance = 3.0f;
inline constexpr float DodgeDuration = 0.25f;

// An entity that can dodge (the player, Space; see DodgeSystem). While `time_left` is above
// 0 it dashes along `direction` (normalized) and cannot be hit. Not saved.
struct Dodger {
    float time_left = 0.0f;
    WorldPoint direction{};
};

// Whether the dodger is in the middle of a dash (cannot be hit).
constexpr bool is_dodging(const Dodger& dodger) { return dodger.time_left > 0.0f; }

} // namespace world
