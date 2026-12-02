#include "scene/world/core/systems/build_system.hpp"

#include <cmath>
#include <vector>

#include "logging/logger.hpp"
#include "text/parse.hpp"
#include "scene/world/core/occupancy.hpp"

#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/construction/build_rules.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/site_health.hpp"

namespace world {

BuildSystem::BuildSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                         const EntityFactory& factory)
    : registry_(registry),
      bus_(bus),
      terrain_(terrain),
      factory_(factory),
      subscription_(event::subscribe_scoped<BuildRequested>(bus, [this](const BuildRequested& request) {
          const Construction* construction = find_construction(request.type);
          if (construction == nullptr) {
              return;
          }
          if (build(registry_, factory_, *construction, request.tile, terrain_, request.payer) !=
              BuildResult::Ok) {
              return;
          }
          logging::info("Placed " + construction->name + " at (" + text::format(request.tile.x) +
                        ", " + text::format(request.tile.y) + ")");
          bus_.publish(BuildingPlaced{request.tile});
      })) {}

ConstructionWorkSystem::ConstructionWorkSystem(core::Registry& registry, event::EventBus& bus)
    : registry_(registry), bus_(bus) {}

void ConstructionWorkSystem::update(float delta_time) {
    std::vector<core::EntityId> finished;
    registry_.each<Builder, Position>([&](core::EntityId id, Builder& builder, Position& at) {
        ConstructionSite* site = registry_.get<ConstructionSite>(builder.site);
        const Position* site_at = registry_.get<Position>(builder.site);
        if (site == nullptr || site_at == nullptr || !same_faction(registry_, id, builder.site)) {
            return;
        }
        if (distance_to_building(registry_, builder.site, at.point) > BuildReach || site->progress >= site->effort) {
            return;
        }
        const float before = site->progress;
        site->progress += builder.rate * delta_time;
        grow_site_health(registry_, builder.site, before, site->progress);
        if (site->progress >= site->effort) {
            finished.push_back(builder.site);
        }
    });
    for (const core::EntityId id : finished) {
        complete_construction(registry_, bus_, id);
    }
}

void complete_construction(core::Registry& registry, event::EventBus& bus, core::EntityId site) {
    const ConstructionSite* unfinished = registry.get<ConstructionSite>(site);
    if (unfinished == nullptr) {
        return;
    }
    // The remaining share of health (covers the dev finish cheat).
    grow_site_health(registry, site, unfinished->progress, unfinished->effort);
    registry.remove<ConstructionSite>(site);
    registry.each<Builder>([site](core::EntityId, Builder& builder) {
        if (builder.site == site) {
            builder.site = 0;
        }
    });
    bus.publish(BuildingCompleted{site});
}

} // namespace world
