#include "scene/world/core/construction/construction_builder.hpp"

#include <algorithm>

#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/territory_claim.hpp"

#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/worker.hpp"

namespace world {

ConstructionBuilder::ConstructionBuilder(std::string name, std::string icon) {
    construction_.name = std::move(name);
    construction_.icon = std::move(icon);
}

ConstructionBuilder& ConstructionBuilder::type(BuildingType type) {
    construction_.type = type;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::size(int width, int height) {
    construction_.size = TileSize{width, height};
    return *this;
}

ConstructionBuilder& ConstructionBuilder::cost(Item item, int count) {
    construction_.cost.push_back({item, count});
    return *this;
}

ConstructionBuilder& ConstructionBuilder::effort(float work) {
    construction_.effort = work;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::needs_headquarters() {
    construction_.rules.push_back(std::make_shared<NeedsHeadquartersRule>());
    return *this;
}

ConstructionBuilder& ConstructionBuilder::needs_ore(ItemCategory category) {
    construction_.rules.push_back(std::make_shared<NeedsOreRule>(category));
    return *this;
}

ConstructionBuilder& ConstructionBuilder::claims(int radius) {
    claim_radius_ = radius;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::health(int hit_points) {
    health_ = hit_points;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::unique() {
    construction_.rules.push_back(std::make_shared<UniqueRule>());
    return *this;
}

ConstructionBuilder& ConstructionBuilder::consumes(Item item, int count, std::size_t slots) {
    recipe().inputs.push_back({item, count});
    // Another method may consume it already: its section is shared.
    if (std::ranges::find(consumed_, item.type) != consumed_.end()) {
        return *this;
    }
    consumed_.push_back(item.type);
    add_section(item, slots);
    return *this;
}

ConstructionBuilder& ConstructionBuilder::produces(Item item, int count) {
    if (!recipe().output) {
        recipe().output = item;
        recipe().output_count = count;
    } else {
        recipe().byproducts.push_back({item, count});
    }
    if (item.category == ItemCategory::Liquid) {
        add_section(item, InputSlots);
    }
    return *this;
}

void ConstructionBuilder::add_section(Item item, std::size_t slots) {
    if (item.category == ItemCategory::Liquid) {
        tanks_.emplace_back(static_cast<int>(slots) * item.max_stack, item.type);
        return;
    }
    sections_.emplace_back(slots, item.type);
}

ConstructionBuilder& ConstructionBuilder::stores(Item item, std::size_t slots) {
    add_section(item, slots);
    return *this;
}

ConstructionBuilder& ConstructionBuilder::mines_ore() {
    recipe().output = std::nullopt;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::spawns(std::string archetype, std::string label) {
    recipe().spawns = UnitOutput{std::move(archetype), std::move(label)};
    return *this;
}

ConstructionBuilder& ConstructionBuilder::crafts_per_second(float rate) {
    recipe().rate = rate;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::method(std::string name) {
    methods_.push_back({std::move(name), recipe()});
    if (!first_method_recipe_) {
        first_method_recipe_ = recipe();
    }
    recipe_.reset(); // the next recipe facts describe the next method
    return *this;
}

ConstructionBuilder& ConstructionBuilder::planned_method(std::string name) {
    methods_.push_back({std::move(name), std::nullopt});
    return *this;
}

ConstructionBuilder& ConstructionBuilder::storage(std::size_t general_slots) {
    general_slots_ = general_slots;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::tank(int capacity) {
    tank_capacity_ = capacity;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::workers(int needed) {
    workers_ = needed;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::power(float demand_kw) {
    power_kw_ = demand_kw;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::houses(int workers) {
    houses_ = workers;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::recruits() {
    recruits_ = true;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::supplies(std::size_t slots) {
    supplies_ = true;
    sections_.emplace_back(slots, ItemType::Weapon);
    sections_.emplace_back(slots, ItemType::Ammo);
    return *this;
}

ConstructionBuilder& ConstructionBuilder::augments() {
    augments_ = true;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::training_target() {
    training_target_ = true;
    return *this;
}

ConstructionBuilder& ConstructionBuilder::solar(float power_kw) {
    generator_ = GeneratorSpec{GeneratorType::Solar, std::nullopt, 0.0f, power_kw};
    return *this;
}

ConstructionBuilder& ConstructionBuilder::burns(Item fuel, float per_second, float power_kw,
                                                std::size_t slots) {
    generator_ = GeneratorSpec{GeneratorType::Coal, ItemStack{fuel, 1}, per_second, power_kw};
    sections_.emplace_back(slots, fuel.type);
    return *this;
}

Recipe& ConstructionBuilder::recipe() {
    if (!recipe_) {
        recipe_ = Recipe{};
    }
    return *recipe_;
}

Construction ConstructionBuilder::build() const {
    Construction construction = construction_;
    Blueprint& blueprint = construction.blueprint;
    if (general_slots_ || !sections_.empty()) {
        SolidInventory inventory{general_slots_.value_or(0)};
        for (const auto& [slots, item] : sections_) {
            inventory.append(slots, item);
        }
        blueprint.with(inventory);
    }
    if (tank_capacity_ || !tanks_.empty()) {
        LiquidInventory tanks{tank_capacity_.value_or(0)};
        for (const auto& [capacity, liquid] : tanks_) {
            tanks.append(capacity, liquid);
        }
        blueprint.with(tanks);
    }
    const std::optional<Recipe>& made = first_method_recipe_ ? first_method_recipe_ : recipe_;
    if (made) {
        blueprint.with(Producer{*made});
    }
    if (!methods_.empty()) {
        blueprint.with(ProductionMethods{methods_});
    }
    if (generator_) {
        blueprint.with(Generator{*generator_});
    }
    if (power_kw_) {
        blueprint.with(PowerConsumer{*power_kw_});
    }
    if (houses_) {
        blueprint.with(Housing{*houses_});
    }
    if (recruits_) {
        blueprint.with(Recruiter{});
    }
    if (supplies_) {
        blueprint.with(Supply{});
    }
    if (augments_) {
        blueprint.with(Augmenter{});
    }
    const int hit_points = health_.value_or(DefaultBuildingHealthPerTile * construction.size.width *
                                            construction.size.height);
    blueprint.with(Health{hit_points, hit_points});
    const int claim_radius = claim_radius_.value_or(DefaultClaimRadius);
    if (claim_radius > 0) {
        blueprint.with(TerritoryClaim{claim_radius});
    }
    if (training_target_) {
        blueprint.with(TrainingTarget{});
    }
    if (made) {
        blueprint.with(BuildingStatus{});
    }
    if (workers_) {
        blueprint.with(Staffing{*workers_});
    }
    return construction;
}

} // namespace world
