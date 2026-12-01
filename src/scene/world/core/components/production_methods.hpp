#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/building.hpp"

namespace world {

// One thing a building can be set to make. A method without a recipe is planned but not
// available yet (listed, never selectable).
struct ProductionMethod {
    std::string name;
    std::optional<Recipe> recipe = std::nullopt;

    bool available() const { return recipe.has_value(); }
};

// A producer that can switch what it makes (the Vehicle Factory: Battle Tank, Cargo
// Truck...). `selected` indexes `methods`; its recipe is the one in the building's Producer.
struct ProductionMethods {
    std::vector<ProductionMethod> methods;
    std::size_t selected = 0;
};

// Sets `building` to make its method `index`: the Producer takes that recipe and starts
// over (progress 0; the inventory is kept). Refused (false, nothing changes) when the
// building has no ProductionMethods or Producer, the index is out of range or the method is
// not available. Selecting the current method changes nothing and is accepted.
bool select_production_method(core::Registry& registry, core::EntityId building,
                              std::size_t index);

// The index of the method named `name`, if the building has one.
std::optional<std::size_t> find_production_method(const ProductionMethods& methods,
                                                  const std::string& name);

} // namespace world
