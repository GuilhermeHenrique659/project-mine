#include "scene/world/render/building_details.hpp"

#include <cmath>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/fuel_tank.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "text/parse.hpp"

namespace scene::world {

namespace {

std::string state_text(const ::world::BuildingStatus& status) {
    if (status.state == ::world::BuildingState::Working) {
        return "State: Working";
    }
    switch (status.reason) {
        case ::world::IdleReason::NoPower: return "State: Idle (no power)";
        case ::world::IdleReason::NoResource: return "State: Idle (no ore)";
        case ::world::IdleReason::NoWorkers: return "State: Idle (no workers)";
        case ::world::IdleReason::MissingInput: return "State: Idle (missing input)";
        case ::world::IdleReason::OutputFull: return "State: Idle (output full)";
        case ::world::IdleReason::None: break;
    }
    return "State: Idle";
}

// What a tank is labelled with: the liquid in it, else the one it is kept for, else "Liquid".
std::string tank_name(const ::world::Tank& tank) {
    if (tank.liquid) {
        return ::world::to_string(tank.liquid->type);
    }
    if (tank.filter) {
        return ::world::to_string(*tank.filter);
    }
    return "Liquid";
}

} // namespace

std::vector<std::string> building_details(const core::Registry& registry, core::EntityId id) {
    std::vector<std::string> lines;
    if (const auto* status = registry.get<::world::BuildingStatus>(id)) {
        lines.push_back(state_text(*status));
    }
    if (const auto* consumer = registry.get<::world::PowerConsumer>(id)) {
        std::string line = "Power: " + text::format(consumer->demand_kw) + " kW";
        if (consumer->share < 1.0f) {
            const auto percent = static_cast<int>(std::lround(consumer->share * 100.0f));
            line += " (" + text::format(percent) + "% power)";
        }
        lines.push_back(line);
    }
    if (const auto* generator = registry.get<::world::Generator>(id)) {
        if (!generator->spec.input) {
            lines.push_back("Generates: " + text::format(generator->spec.power_kw) + " kW");
        } else {
            const auto output = static_cast<int>(std::lround(generator->output_kw));
            const auto percent = static_cast<int>(std::lround(generator->efficiency * 100.0f));
            lines.push_back("Generates: " + text::format(output) + " / " +
                            text::format(generator->spec.power_kw) + " kW (" +
                            text::format(percent) + "% efficiency)");
        }
    }
    if (const auto* fuel = registry.get<::world::FuelTank>(id)) {
        lines.push_back("Fuel: " + text::format(fuel->amount()) + " / " + text::format(fuel->capacity()));
    }
    // The cargo / stock tanks (a vehicle's fuel is its FuelTank, above); one line per tank.
    if (const auto* liquids = registry.get<::world::LiquidInventory>(id)) {
        for (const ::world::Tank& tank : liquids->tanks()) {
            if (tank.capacity <= 0) {
                continue;
            }
            lines.push_back(tank_name(tank) + ": " + text::format(tank.amount) + " / " +
                            text::format(tank.capacity));
        }
    }
    return lines;
}

} // namespace scene::world
