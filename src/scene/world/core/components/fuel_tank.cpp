#include "scene/world/core/components/fuel_tank.hpp"

#include <cmath>

namespace world {

FuelTank::FuelTank(int capacity, float per_tile_driven) : tank(0), per_tile(per_tile_driven) {
    tank.append(capacity, ItemType::Diesel);
    tank.add(items::Diesel, capacity);
}

void burn_fuel(FuelTank& fuel, float tiles) {
    if (tiles <= 0.0f) {
        return;
    }
    fuel.burned += tiles * fuel.per_tile;
    const int whole = static_cast<int>(std::floor(fuel.burned));
    fuel.burned -= static_cast<float>(whole);
    fuel.tank.remove(items::Diesel, whole);
    if (fuel.empty()) {
        fuel.burned = 0.0f;
    }
}

int refuel(core::Registry& registry, core::EntityId vehicle, Inventory& from) {
    FuelTank* fuel = registry.get<FuelTank>(vehicle);
    if (fuel == nullptr) {
        return 0;
    }
    return transfer_items(from, fuel->tank, items::Diesel, fuel->capacity() - fuel->amount());
}

} // namespace world
