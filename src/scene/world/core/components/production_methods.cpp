#include "scene/world/core/components/production_methods.hpp"

namespace world {

bool select_production_method(core::Registry& registry, core::EntityId building,
                              std::size_t index) {
    auto* methods = registry.get<ProductionMethods>(building);
    auto* producer = registry.get<Producer>(building);
    if (methods == nullptr || producer == nullptr || index >= methods->methods.size()) {
        return false;
    }
    const ProductionMethod& method = methods->methods[index];
    if (!method.available()) {
        return false;
    }
    if (index == methods->selected) {
        return true; // already making it: keep the progress
    }
    methods->selected = index;
    producer->recipe = *method.recipe;
    producer->progress = 0.0f;
    return true;
}

std::optional<std::size_t> find_production_method(const ProductionMethods& methods,
                                                  const std::string& name) {
    for (std::size_t i = 0; i < methods.methods.size(); ++i) {
        if (methods.methods[i].name == name) {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace world
