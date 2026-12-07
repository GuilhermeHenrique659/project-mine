#pragma once

namespace world {

// Marks the entity that plays an AI faction: it has the faction's Owner and its treasury
// (a SolidInventory), and pays for what the AI builds, as the player character does for the
// player. It is not on the map (no Position). Saved through its archetype.
struct AiCommander {
    // The AI's character, 0..1: how eager it is to attack, and how careful. Drawn from the
    // seed when the base starts (start_ai_bases), saved by the AiCommanderCodec.
    float aggressiveness = 0.5f;
    float conservativeness = 0.5f;
};

} // namespace world
