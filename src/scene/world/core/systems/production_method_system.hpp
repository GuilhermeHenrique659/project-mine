#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/system.hpp"

namespace world {

// Applies the player's ProductionMethodRequested with select_production_method() (an
// unavailable method or a building without methods: nothing). Both passed must outlive it.
class ProductionMethodSystem : public System {
public:
    ProductionMethodSystem(core::Registry& registry, event::EventBus& bus);

    void update(float) override {}

private:
    core::Registry& registry_;
    event::ScopedSubscription subscription_;
};

} // namespace world
