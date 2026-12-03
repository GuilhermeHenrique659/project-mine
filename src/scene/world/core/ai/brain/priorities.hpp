#pragma once

#include "scene/world/core/ai/site_choice.hpp"

namespace world {

// What an AI's personality changes in how it plays (see brain/ai_brain.hpp). At the neutral
// personality (aggressiveness and conservativeness 0.5) every number is the AiTuning constant
// it is built around, so the default AI plays as before.
struct AiPriorities {
    // Armed soldiers needed before attacking, and how many of them stay home (below attack_army).
    int attack_army = 0;
    int home_guard = 0;
    // Soldiers kept per finished barracks.
    int army_per_barracks = 0;
    // The share of its generators' power kept free.
    float power_margin = 0.0f;
    // How much each point of enemy strength near a site cuts its appeal.
    float danger_aversion = 0.0f;
    // Whether the first barracks comes before the weapon factory.
    bool early_barracks = false;
};

AiPriorities ai_priorities(const AiPersonality& personality);

} // namespace world
