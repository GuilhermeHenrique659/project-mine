#pragma once

#include <string_view>
#include <vector>

#include "game/save_game.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"

namespace world {

// Archetype of the save records holding the fog: one per faction, with the chunks it has
// seen. They are not entities; WorldModel takes them out before restoring the entities.
inline constexpr std::string_view FogArchetype = "fog_of_war";

// The chunks each faction has seen, as save records. Remembered buildings are not saved:
// after a load, an explored chunk shows its terrain only until it is seen again.
std::vector<game::EntityRecord> fog_records(const FogOfWar& fog);

// Marks explored every chunk of the FogArchetype records among `records`; others are ignored.
void restore_fog(FogOfWar& fog, const std::vector<game::EntityRecord>& records);

} // namespace world
