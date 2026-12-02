#pragma once

namespace world {

// Marks the entity that plays an AI faction: it has the faction's Owner and its treasury
// (a SolidInventory), and pays for what the AI builds, as the player character does for the
// player. It is not on the map (no Position). Saved through its archetype.
struct AiCommander {};

} // namespace world
