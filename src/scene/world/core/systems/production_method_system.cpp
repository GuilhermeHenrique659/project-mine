#include "scene/world/core/systems/production_method_system.hpp"

#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/events/building_events.hpp"

namespace world {

ProductionMethodSystem::ProductionMethodSystem(core::Registry& registry, event::EventBus& bus)
    : registry_(registry),
      subscription_(event::subscribe_scoped<ProductionMethodRequested>(
          bus, [this](const ProductionMethodRequested& request) {
              select_production_method(registry_, request.building, request.method);
          })) {}

} // namespace world
