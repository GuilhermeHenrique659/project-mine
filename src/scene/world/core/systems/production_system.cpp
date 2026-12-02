#include "scene/world/core/systems/production_system.hpp"

#include <algorithm>
#include <unordered_map>

#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/worker_report.hpp"

namespace world {

namespace {
// Slack on "one output is done": slow rates (1/60 per second) add up to just under 1 in
// float, which would delay the output by a whole tick.
constexpr float ProgressEpsilon = 1e-4f;

// Share of the full rate the workers at a building give: present / needed, at most 1; 1
// for a building without Staffing.
float crew_share(const Staffing* staffing, int present) {
    if (staffing == nullptr || staffing->needed <= 0) {
        return 1.0f;
    }
    return std::min(1.0f, static_cast<float>(present) / static_cast<float>(staffing->needed));
}

// Share of the full rate the power at a building gives (see PowerConsumer::share); 1 for a
// building that needs none.
float power_share(const PowerConsumer* power) {
    return power == nullptr ? 1.0f : power->share;
}

// A building's solid slots and liquid tanks seen as one inventory: each item goes to the
// one of its category (none = refused).
class BuildingInventory final : public Inventory {
public:
    BuildingInventory(SolidInventory* solid, LiquidInventory* liquid)
        : solid_(solid), liquid_(liquid) {}

    int add(Item item, int count) override {
        Inventory* target = of(item);
        return target ? target->add(item, count) : count;
    }
    int remove(Item item, int count) override {
        Inventory* target = of(item);
        return target ? target->remove(item, count) : 0;
    }
    int count(Item item) const override {
        const Inventory* target = of(item);
        return target ? target->count(item) : 0;
    }
    bool is_empty() const override {
        return (!solid_ || solid_->is_empty()) && (!liquid_ || liquid_->is_empty());
    }

private:
    Inventory* of(Item item) const {
        if (item.category == ItemCategory::Liquid) return liquid_;
        return solid_;
    }

    SolidInventory* solid_;
    LiquidInventory* liquid_;
};
} // namespace

std::optional<Item> item_from_tile(TileType type) {
    switch (type) {
        case TileType::IronOre: return items::IronOre;
        case TileType::CopperOre: return items::CopperOre;
        case TileType::Coal: return items::Coal;
        case TileType::CrudeOil: return items::Oil;
        case TileType::Grass:
        case TileType::Water: break;
    }
    return std::nullopt;
}

bool ProductionSystem::has_inputs(const Inventory& inventory, const Recipe& recipe) {
    return std::all_of(recipe.inputs.begin(), recipe.inputs.end(), [&](const ItemStack& input) {
        return inventory.count(input.item) >= input.count;
    });
}

void ProductionSystem::update(float delta_time) {
    // Workers standing at their workplace (within BuildReach), per building.
    std::unordered_map<core::EntityId, int> present;
    registry_.each<Worker>([&](core::EntityId id, Worker& worker) {
        if (worker.workplace != 0 && is_at_work(registry_, id)) {
            ++present[worker.workplace];
        }
    });
    registry_.each<Building, Producer>(
        [&](core::EntityId id, Building& building, Producer& producer) {
            if (registry_.has<ConstructionSite>(id) || !handles(producer.recipe)) {
                return;
            }
            SolidInventory* solid = registry_.get<SolidInventory>(id);
            LiquidInventory* liquid = registry_.get<LiquidInventory>(id);
            if (solid == nullptr && liquid == nullptr) {
                return;
            }
            BuildingInventory inventory{solid, liquid};
            const IdleReason reason =
                run(id, building, producer, inventory, present[id], delta_time);
            if (BuildingStatus* status = registry_.get<BuildingStatus>(id)) {
                status->state =
                    reason == IdleReason::None ? BuildingState::Working : BuildingState::Idle;
                status->reason = reason;
            }
        });
}

IdleReason ProductionSystem::run(core::EntityId id, const Building& building, Producer& producer,
                                 Inventory& inventory, int present, float delta_time) {
    const PowerConsumer* power = registry_.get<PowerConsumer>(id);
    if (power != nullptr && !power->powered()) {
        return IdleReason::NoPower;
    }
    if (!has_output(building, producer.recipe)) {
        return IdleReason::NoResource;
    }
    const float crew = crew_share(registry_.get<Staffing>(id), present);
    if (crew <= 0.0f) {
        return IdleReason::NoWorkers;
    }
    producer.progress += producer.recipe.rate * crew * power_share(power) * delta_time;
    while (producer.progress >= 1.0f - ProgressEpsilon) {
        const IdleReason reason = craft(id, building, inventory, producer.recipe);
        if (reason != IdleReason::None) {
            // Waiting: keep one output ready, do not bank more.
            producer.progress = 1.0f;
            return reason;
        }
        producer.progress = std::max(0.0f, producer.progress - 1.0f);
    }
    return IdleReason::None;
}

} // namespace world
