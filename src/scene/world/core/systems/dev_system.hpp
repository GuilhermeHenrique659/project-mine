#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/events/dev_events.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// The faction the developer tools spawn enemies for: the faction of the first AI commander
// that is not `faction`; with none, the number after the highest faction in the registry
// (a side nobody plays, enemy of everyone).
FactionId rival_faction(const core::Registry& registry, FactionId faction);

// Applies the developer tools' requests (events/dev_events.hpp): free items, spawning units
// and vehicles, healing, god mode and finishing construction. It bypasses every game rule
// (cost, power, reach); nothing of the normal game sends these. Everything passed must
// outlive it.
class DevSystem : public System {
public:
    DevSystem(core::Registry& registry, event::EventBus& bus, const EntityFactory& factory,
              const Terrain& terrain);

    void update(float) override {}

private:
    void add_items(const DevItemsRequested& request);
    void spawn(const DevSpawnRequested& request);
    void heal(const DevHealRequested& request);
    void set_god_mode(const DevGodModeRequested& request);
    void finish_construction(const DevFinishConstructionRequested& request);
    void set_ai_personality(const DevAiPersonalityRequested& request);

    core::Registry& registry_;
    event::EventBus& bus_;
    const EntityFactory& factory_;
    const Terrain& terrain_;
    event::ScopedSubscription items_subscription_;
    event::ScopedSubscription spawn_subscription_;
    event::ScopedSubscription heal_subscription_;
    event::ScopedSubscription god_mode_subscription_;
    event::ScopedSubscription construction_subscription_;
    event::ScopedSubscription personality_subscription_;
};

} // namespace world
