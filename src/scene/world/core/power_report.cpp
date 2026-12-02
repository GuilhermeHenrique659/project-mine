#include "scene/world/core/power_report.hpp"

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

PowerReport power_report(const core::Registry& registry, FactionId faction) {
    PowerReport report;
    for (const core::Entity& entity : registry.entities()) {
        if (registry.has<ConstructionSite>(entity.id) || owner_of(registry, entity.id) != faction) {
            continue;
        }
        if (const Generator* generator = registry.get<Generator>(entity.id)) {
            report.generators.push_back(
                {entity.id, entity.label, generator->output_kw, generator->running});
            report.produced_kw += generator->output_kw;
        }
        if (const PowerConsumer* consumer = registry.get<PowerConsumer>(entity.id)) {
            report.consumers.push_back(
                {entity.id, entity.label, consumer->demand_kw, consumer->share >= 1.0f});
            report.demand_kw += consumer->demand_kw;
        }
    }
    return report;
}

} // namespace world
