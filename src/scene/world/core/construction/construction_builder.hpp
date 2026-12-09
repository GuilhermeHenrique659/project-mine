#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/construction/construction.hpp"

namespace world {

// Reads a catalog entry as a list of facts instead of nested initialisers:
//
//   ConstructionBuilder{"Steelworks", "icon_steelworks"}
//       .type(BuildingType::Steelworks).size(3, 3)
//       .cost(items::IronOre, 300).effort(1200.0f).needs_headquarters()
//       .consumes(items::IronOre, 2).consumes(items::Coal, 2).produces(items::Steel)
//       .crafts_per_second(2.0f).storage(10).workers(50).power(200.0f)
//       .build();
//
// build() turns the facts into the Construction and its Blueprint: a SolidInventory (general
// slots + one filtered section per solid input or fuel) and/or a LiquidInventory (tank(), plus a
// filtered tank per liquid input or product), a Producer + BuildingStatus when it
// produces, Staffing, PowerConsumer, Generator, Housing, Recruiter, Supply, Augmenter and
// Health (every building has one; see health()) and TrainingTarget when given.
class ConstructionBuilder {
public:
    // Hit points per tile of its footprint for a building that does not say health().
    static constexpr int DefaultBuildingHealthPerTile = 150;

    // Claim radius of a building that does not say claims().
    static constexpr int DefaultClaimRadius = 3;

    // Filtered slots given to each recipe input and fuel unless said otherwise.
    static constexpr std::size_t InputSlots = 5;

    ConstructionBuilder(std::string name, std::string icon);

    // What it is and where it goes.
    ConstructionBuilder& type(BuildingType type);
    ConstructionBuilder& size(int width, int height);

    // What it takes to build.
    ConstructionBuilder& cost(Item item, int count);
    ConstructionBuilder& effort(float work);
    ConstructionBuilder& needs_headquarters();
    // Stands on an ore whose item is of `category` (see NeedsOreRule).
    ConstructionBuilder& needs_ore(ItemCategory category = ItemCategory::Solid);
    ConstructionBuilder& unique();
    // Hit points of the finished building; without it, DefaultBuildingHealthPerTile per tile.
    ConstructionBuilder& health(int hit_points);
    // Territory it claims once finished: the tiles within `radius` of the middle of its
    // footprint (TerritoryClaim); 0 claims nothing. Without it, DefaultClaimRadius.
    ConstructionBuilder& claims(int radius);

    // What it consumes and makes. Each input gets its own filtered section of `slots` (a
    // liquid: its own tank of `slots` * max_stack units). The first produces() is the
    // recipe's output, later ones are byproducts of the same craft; a liquid product gets
    // its own tank of InputSlots * max_stack units (solids go to the general slots).
    ConstructionBuilder& consumes(Item item, int count, std::size_t slots = InputSlots);
    ConstructionBuilder& produces(Item item, int count = 1);
    // Makes an entity of `archetype` (labelled `label`) per craft instead of an item.
    ConstructionBuilder& spawns(std::string archetype, std::string label);
    // Produces the ore under the building (a mine).
    ConstructionBuilder& mines_ore();
    ConstructionBuilder& crafts_per_second(float rate);
    // Names the recipe given so far as a production method the player can select
    // (ProductionMethods); the first method is the one a new building makes. The recipe
    // facts after it (consumes, produces, spawns, crafts_per_second) start the next
    // method's recipe; an input several methods consume gets one shared section.
    ConstructionBuilder& method(std::string name);
    // Lists a method that is not available yet (no recipe, cannot be selected).
    ConstructionBuilder& planned_method(std::string name);

    // What it runs on.
    ConstructionBuilder& storage(std::size_t general_slots);
    // A LiquidInventory of `capacity` units instead of slots.
    ConstructionBuilder& tank(int capacity);
    ConstructionBuilder& workers(int needed);
    ConstructionBuilder& power(float demand_kw);
    ConstructionBuilder& houses(int workers);
    // Soldiers can be recruited at it (Recruiter).
    ConstructionBuilder& recruits();
    // Holds only `item`, kept apart from any other stock: a filtered section of `slots` (a
    // liquid: a filtered tank of `slots` * max_stack units). Unlike consumes(), no recipe.
    ConstructionBuilder& stores(Item item, std::size_t slots);
    // Soldiers resupply at it (Supply): a filtered section of `slots` for Weapon and one for Ammo.
    ConstructionBuilder& supplies(std::size_t slots = InputSlots);
    // Installs augments in units (Augmenter, see AugmentSystem); its stock comes from stores().
    ConstructionBuilder& augments();
    // It can be shot for practice: TrainingTarget, restored to full health instead of destroyed.
    ConstructionBuilder& training_target();

    // Power it generates: from nothing, or by burning `fuel` per second.
    ConstructionBuilder& solar(float power_kw);
    ConstructionBuilder& burns(Item fuel, float per_second, float power_kw,
                               std::size_t slots = InputSlots);

    Construction build() const;

private:
    Construction construction_;
    std::optional<std::size_t> general_slots_;
    std::optional<int> tank_capacity_;
    std::vector<std::pair<std::size_t, ItemType>> sections_;
    std::vector<std::pair<int, ItemType>> tanks_;
    // The recipe being written, and the first method's (what a new building makes).
    std::optional<Recipe> recipe_;
    std::optional<Recipe> first_method_recipe_;
    std::vector<ItemType> consumed_;
    std::vector<ProductionMethod> methods_;
    std::optional<int> health_;
    std::optional<int> claim_radius_;
    std::optional<int> workers_;
    std::optional<float> power_kw_;
    std::optional<int> houses_;
    bool recruits_ = false;
    bool supplies_ = false;
    bool augments_ = false;
    bool training_target_ = false;
    std::optional<GeneratorSpec> generator_;

    Recipe& recipe();
    void add_section(Item item, std::size_t slots);
};

} // namespace world
