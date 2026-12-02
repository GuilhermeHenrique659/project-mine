#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// Places buildings: on each BuildRequested it runs build() for the catalog entry of the
// type, paid by the request's payer (and owned by its faction), and publishes
// BuildingPlaced for it. Refused requests change and publish nothing. Everything passed
// must outlive it.
class BuildSystem : public System {
public:
    BuildSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                const EntityFactory& factory);

    void update(float) override {}

private:
    core::Registry& registry_;
    event::EventBus& bus_;
    const Terrain& terrain_;
    const EntityFactory& factory_;
    event::ScopedSubscription subscription_;
};

// Finishes the construction site `site` at once: removes its ConstructionSite, frees its
// builders and publishes BuildingCompleted. Nothing when it is not a site.
void complete_construction(core::Registry& registry, event::EventBus& bus, core::EntityId site);

// Builders work on their site: each one with a site of its own faction in reach (BuildReach)
// adds rate * dt to its progress. A site that reaches its effort is removed, which finishes the building;
// BuildingCompleted is published for it and its builders stop working on it.
class ConstructionWorkSystem : public System {
public:
    ConstructionWorkSystem(core::Registry& registry, event::EventBus& bus);

    void update(float delta_time) override;

private:
    core::Registry& registry_;
    event::EventBus& bus_;
};

} // namespace world
