#pragma once

#include "core/registry.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// How often (seconds) the fog of war is recomputed: a unit crosses a chunk in seconds, so
// a few times a second is enough and spares a pass over every entity on each tick.
inline constexpr float FogUpdateInterval = 0.25f;

// Keeps the fog of war of every faction up to date (FogOfWar::update), on the first tick and
// then every FogUpdateInterval.
class FogSystem : public System {
public:
    FogSystem(const core::Registry& registry, FogOfWar& fog) : registry_(registry), fog_(fog) {}

    void update(float delta_time) override {
        elapsed_ -= delta_time;
        if (elapsed_ > 0.0f) {
            return;
        }
        elapsed_ = FogUpdateInterval;
        fog_.update(registry_);
    }

private:
    const core::Registry& registry_;
    FogOfWar& fog_;
    float elapsed_ = 0.0f;
};

} // namespace world
