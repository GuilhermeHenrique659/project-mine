#pragma once

#include <cstdint>

namespace world {

// Who something belongs to: a side of the game (the player, an AI base, later another
// player over the network). A distinct type, so it is never mixed up with an EntityId.
// Factions are plain numbers: nothing in the simulation assumes which one is the local
// player (the scene model knows that), so more factions need no new code.
enum class FactionId : std::uint16_t {};

// Belongs to nobody (scenery, test entities). Entities of no faction are a group of their
// own: they share power, routes and supplies only with each other.
inline constexpr FactionId NoFaction{0};

// The faction of the player of a single-player game, and of everything in a save written
// before factions existed.
inline constexpr FactionId PlayerFaction{1};

// The faction an entity belongs to. Buildings take the faction of whoever placed them,
// units the faction of the building they came out of. Saved.
struct Owner {
    FactionId faction = NoFaction;
};

} // namespace world
