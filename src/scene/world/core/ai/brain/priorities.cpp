#include "scene/world/core/ai/brain/priorities.hpp"

#include <algorithm>
#include <cmath>

#include "scene/world/core/ai/ai_military.hpp"
#include "scene/world/core/ai/ai_tuning.hpp"

namespace world {

AiPriorities ai_priorities(const AiPersonality& personality) {
    const float aggression = personality.aggressiveness - AiNeutralTrait;
    const float caution = personality.conservativeness - AiNeutralTrait;
    AiPriorities priorities;
    priorities.attack_army =
        std::max(2, static_cast<int>(std::lround(AiAttackArmySize - AiAttackArmySwing * aggression)));
    const int guard = static_cast<int>(
        std::lround(AiHomeGuard + AiHomeGuardCautionSwing * caution - AiHomeGuardAggressionSwing * aggression));
    priorities.home_guard = std::clamp(guard, 1, priorities.attack_army - 1);
    priorities.army_per_barracks = static_cast<int>(
        std::lround(AiArmySize * (1.0f + AiArmyAggressionSwing * aggression)));
    priorities.power_margin = AiPowerMargin + AiPowerMarginCautionSwing * caution;
    priorities.danger_aversion = AiNeutralDangerAversion * (1.0f + 2.0f * caution);
    priorities.early_barracks = personality.aggressiveness >= AiEarlyBarracksAggressiveness;
    return priorities;
}

} // namespace world
