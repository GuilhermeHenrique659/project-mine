#include "scene/world/core/save/codecs.hpp"

#include "scene/world/core/components/fuel_tank.hpp"

#include <algorithm>
#include <optional>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include "scene/world/core/components/ai_commander.hpp"
#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/production_methods.hpp"
#include "scene/world/core/components/route_follower.hpp"
#include "scene/world/core/components/route_truck.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/site_health.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/passive_skills.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/position.hpp"
#include "text/parse.hpp"

namespace world {

namespace {

// Empty when the key is missing or its value is not exactly one float.
std::optional<float> parse_float(const Fields& fields, const std::string& key) {
    const auto found = fields.find(key);
    if (found == fields.end()) {
        return std::nullopt;
    }
    return text::parse<float>(found->second);
}

CharacterState parse_state(const std::string& text) {
    if (text == to_string(CharacterState::Moving)) {
        return CharacterState::Moving;
    }
    if (text == to_string(CharacterState::Running)) {
        return CharacterState::Running;
    }
    return CharacterState::Idle;
}

constexpr std::string_view InventoryPrefix = "inventory.";
// The content of a LiquidInventory's tank: "<item key>:<amount>", under "tank" for the first
// tank and "tank.<index>" for the others.
constexpr std::string_view TankField = "tank";

std::string tank_field(std::size_t index) {
    if (index == 0) {
        return std::string(TankField);
    }
    return std::string(TankField) + "." + text::format(index);
}

// Save-file names of the item types: stable keys, not the names shown to the player.
constexpr std::array<std::pair<ItemType, std::string_view>, 13> ItemKeys{{
    {ItemType::IronOre, "IronOre"},
    {ItemType::CopperOre, "CopperOre"},
    {ItemType::Coal, "Coal"},
    {ItemType::Steel, "Steel"},
    {ItemType::Electronics, "Electronics"},
    {ItemType::Tool, "Tool"},
    {ItemType::Ammo, "Ammo"},
    {ItemType::Weapon, "Weapon"},
    {ItemType::Oil, "Oil"},
    {ItemType::Fuel, "Fuel"},
    {ItemType::Engine, "Engine"},
    {ItemType::Plastic, "Plastic"},
    {ItemType::Sulfur, "Sulfur"},
}};

std::string_view item_key(ItemType type) {
    for (const auto& [key_type, key] : ItemKeys) {
        if (key_type == type) {
            return key;
        }
    }
    return {};
}

std::optional<ItemType> parse_item_key(std::string_view text) {
    // Saves from before Gas and Diesel were unified into Fuel.
    if (text == "Gas" || text == "Diesel") {
        return ItemType::Fuel;
    }
    for (const auto& [type, key] : ItemKeys) {
        if (key == text) {
            return type;
        }
    }
    return std::nullopt;
}

// "<ItemType>:<count>", empty when the type is unknown or the count is not positive.
std::optional<ItemStack> parse_amount(std::string_view text) {
    const auto colon = text.find(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    const auto type = parse_item_key(text.substr(0, colon));
    const auto count = text::parse<int>(text.substr(colon + 1));
    if (!type || !count) {
        return std::nullopt;
    }
    if (*count <= 0) {
        return std::nullopt;
    }
    return ItemStack{item_of(*type), *count};
}

// Like parse_amount(), also empty when the count does not fit one stack of the item.
std::optional<ItemStack> parse_stack(std::string_view text) {
    const auto stack = parse_amount(text);
    if (!stack || stack->count > stack->item.max_stack) {
        return std::nullopt;
    }
    return stack;
}

// "<prefix>.x" / "<prefix>.y" of a building's tile; nothing when `building` is not one.
void write_tile(const core::Registry& registry, core::EntityId building, const std::string& prefix,
                Fields& fields) {
    const Building* found = registry.get<Building>(building);
    if (found == nullptr) {
        return;
    }
    fields[prefix + ".x"] = text::format(found->tile.x);
    fields[prefix + ".y"] = text::format(found->tile.y);
}

std::optional<TileCoord> read_tile(const Fields& fields, const std::string& prefix) {
    const auto x = fields.find(prefix + ".x");
    const auto y = fields.find(prefix + ".y");
    if (x == fields.end() || y == fields.end()) {
        return std::nullopt;
    }
    const auto tx = text::parse<int>(x->second);
    const auto ty = text::parse<int>(y->second);
    if (!tx || !ty) {
        return std::nullopt;
    }
    return TileCoord{*tx, *ty};
}

// The HaulMode saved under `key` (Take when missing or unknown).
HaulMode read_mode(const Fields& fields, const std::string& key) {
    const auto mode = fields.find(key);
    HaulMode parsed = HaulMode::Take;
    for (const HaulMode known : {HaulMode::Put, HaulMode::Both}) {
        if (mode != fields.end() && mode->second == to_string(known)) {
            parsed = known;
        }
    }
    return parsed;
}

} // namespace

void WorkerCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const Worker* worker = registry.get<Worker>(id);
    if (worker == nullptr) {
        return;
    }
    fields["worker.state"] = to_string(worker->state);
    write_tile(registry, worker->workplace, "worker.workplace", fields);
    if (const Builder* builder = registry.get<Builder>(id)) {
        write_tile(registry, builder->site, "worker.site", fields);
    }
    const RouteFollower* follower = registry.get<RouteFollower>(id);
    if (follower != nullptr && !registry.has<Hauler>(id)) {
        write_tile(registry, follower->route.to, "worker.route", fields);
        fields["worker.route.forward"] = follower->forward ? "1" : "0";
    }
}

void WorkerCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    Worker* worker = registry.get<Worker>(id);
    if (worker == nullptr) {
        return;
    }
    const auto state = fields.find("worker.state");
    worker->state = state != fields.end() && state->second == to_string(WorkerState::Working)
                        ? WorkerState::Working
                        : WorkerState::Idle;
    PendingWorkerLinks links{read_tile(fields, "worker.workplace"), read_tile(fields, "worker.site"),
                             read_tile(fields, "worker.route")};
    const auto forward = fields.find("worker.route.forward");
    links.forward = forward == fields.end() || forward->second != "0";
    registry.add(id, links);
}

void RouteTruckCodec::write(const core::Registry& registry, core::EntityId id,
                            Fields& fields) const {
    const RouteTruck* truck = registry.get<RouteTruck>(id);
    if (truck == nullptr) {
        return;
    }
    write_tile(registry, truck->route.from, "truck.from", fields);
    write_tile(registry, truck->route.to, "truck.to", fields);
    fields["truck.mode"] = to_string(truck->mode);
    fields["truck.leg"] = to_string(truck->leg);
    fields["truck.busy"] = text::format(truck->busy);
}

void RouteTruckCodec::read(core::Registry& registry, core::EntityId id,
                           const Fields& fields) const {
    const auto from = read_tile(fields, "truck.from");
    const auto to = read_tile(fields, "truck.to");
    if (!from || !to || !registry.has<Vehicle>(id)) {
        return;
    }
    const auto leg = fields.find("truck.leg");
    const bool to_destination =
        leg != fields.end() && leg->second == to_string(TruckLeg::ToDestination);
    registry.add(id, PendingTruckLinks{*from, *to, read_mode(fields, "truck.mode"),
                                       to_destination ? TruckLeg::ToDestination
                                                      : TruckLeg::ToStorage,
                                       parse_float(fields, "truck.busy").value_or(0.0f)});
}

void HaulerCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const Hauler* hauler = registry.get<Hauler>(id);
    if (hauler == nullptr) {
        return;
    }
    write_tile(registry, hauler->route.from, "hauler.from", fields);
    write_tile(registry, hauler->route.to, "hauler.to", fields);
    fields["hauler.mode"] = to_string(hauler->mode);
    fields["hauler.joined"] = hauler->joined ? "1" : "0";
    const RouteFollower* follower = registry.get<RouteFollower>(id);
    fields["hauler.forward"] = follower == nullptr || follower->forward ? "1" : "0";
}

void HaulerCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    const auto from = read_tile(fields, "hauler.from");
    const auto to = read_tile(fields, "hauler.to");
    if (!from || !to || !registry.has<Worker>(id)) {
        return;
    }
    const auto flag = [&fields](const std::string& key) {
        const auto found = fields.find(key);
        return found != fields.end() && found->second == "1";
    };
    registry.add(id, PendingHaulerLinks{*from, *to, read_mode(fields, "hauler.mode"),
                                        flag("hauler.joined"),
                                        flag("hauler.forward")});
}

void PositionCodec::write(const core::Registry& registry, core::EntityId id,
                          Fields& fields) const {
    const Position* position = registry.get<Position>(id);
    if (position == nullptr) {
        return;
    }
    fields["position.x"] = text::format(position->point.x);
    fields["position.y"] = text::format(position->point.y);
}

void PositionCodec::read(core::Registry& registry, core::EntityId id,
                         const Fields& fields) const {
    Position* position = registry.get<Position>(id);
    // A building's position is its footprint's centre (set by the BuildingCodec), never
    // the saved one: saves from before footprints have it on the origin tile.
    if (position == nullptr || registry.has<Building>(id)) {
        return;
    }
    const auto x = parse_float(fields, "position.x");
    const auto y = parse_float(fields, "position.y");
    if (!x || !y) {
        return;
    }
    position->point = WorldPoint{*x, *y};
}

CharacterState saved_state(CharacterState state) {
    switch (state) {
        case CharacterState::Moving:
        case CharacterState::Running: return CharacterState::Idle;
        case CharacterState::Idle: break;
    }
    return state;
}

void CharacterCodec::write(const core::Registry& registry, core::EntityId id,
                           Fields& fields) const {
    const Character* character = registry.get<Character>(id);
    if (character == nullptr) {
        return;
    }
    fields["state"] = to_string(saved_state(character->state));
}

void CharacterCodec::read(core::Registry& registry, core::EntityId id,
                          const Fields& fields) const {
    Character* character = registry.get<Character>(id);
    const auto found = fields.find("state");
    if (character == nullptr || found == fields.end()) {
        return;
    }
    // The same rule as on write: movement intent is not saved, so nobody loads mid-stride.
    character->state = saved_state(parse_state(found->second));
}

void OwnerCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    fields["owner"] = text::format(static_cast<int>(owner_of(registry, id)));
}

void OwnerCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    const auto found = fields.find("owner");
    if (found == fields.end()) {
        set_owner(registry, id, PlayerFaction);
        return;
    }
    const auto number = text::parse<int>(found->second);
    if (!number || *number < 0 || *number > std::numeric_limits<std::uint16_t>::max()) {
        return;
    }
    set_owner(registry, id, static_cast<FactionId>(*number));
}

void PlayerControlledCodec::write(const core::Registry& registry, core::EntityId id,
                                  Fields& fields) const {
    if (registry.has<PlayerControlled>(id)) {
        fields["player"] = "1";
    }
}

void PlayerControlledCodec::read(core::Registry& registry, core::EntityId id,
                                 const Fields& fields) const {
    const auto found = fields.find("player");
    if (found == fields.end() || found->second != "1") {
        return;
    }
    registry.add(id, PlayerControlled{});
}

void InventoryCodec::write(const core::Registry& registry, core::EntityId id,
                           Fields& fields) const {
    if (const LiquidInventory* tanks = registry.get<LiquidInventory>(id)) {
        for (std::size_t index = 0; index < tanks->tanks().size(); ++index) {
            const Tank& tank = tanks->tanks()[index];
            if (!tank.liquid || tank.amount == 0) {
                continue;
            }
            fields[tank_field(index)] =
                std::string(item_key(tank.liquid->type)) + ":" + text::format(tank.amount);
        }
    }
    const SolidInventory* inventory = registry.get<SolidInventory>(id);
    if (inventory == nullptr) {
        return;
    }
    const auto& slots = inventory->slots();
    for (std::size_t index = 0; index < slots.size(); ++index) {
        if (!slots[index]) {
            continue;
        }
        fields[std::string(InventoryPrefix) + text::format(index)] =
            std::string(item_key(slots[index]->item.type)) + ":" + text::format(slots[index]->count);
    }
}

void InventoryCodec::read(core::Registry& registry, core::EntityId id,
                          const Fields& fields) const {
    if (LiquidInventory* tanks = registry.get<LiquidInventory>(id)) {
        for (std::size_t index = 0; index < tanks->tanks().size(); ++index) {
            const auto field = fields.find(tank_field(index));
            const auto stack = field == fields.end() ? std::nullopt : parse_amount(field->second);
            if (stack) {
                tanks->set_tank(index, stack);
            }
        }
    }
    SolidInventory* inventory = registry.get<SolidInventory>(id);
    if (inventory == nullptr) {
        return;
    }
    for (const auto& [key, value] : fields) {
        if (!key.starts_with(InventoryPrefix)) {
            continue;
        }
        const auto index = text::parse<std::size_t>(key.substr(InventoryPrefix.size()));
        const auto stack = parse_stack(value);
        if (!index || *index >= inventory->capacity() || !stack) {
            continue;
        }
        inventory->set_slot(*index, stack);
    }
}

void BuildingCodec::write(const core::Registry& registry, core::EntityId id,
                          Fields& fields) const {
    const Building* building = registry.get<Building>(id);
    if (building == nullptr) {
        return;
    }
    fields["building.type"] = std::string(building_type_key(building->type));
    fields["building.x"] = text::format(building->tile.x);
    fields["building.y"] = text::format(building->tile.y);
}

void BuildingCodec::read(core::Registry& registry, core::EntityId id,
                         const Fields& fields) const {
    const auto type_field = fields.find("building.type");
    const auto x_field = fields.find("building.x");
    const auto y_field = fields.find("building.y");
    if (!registry.has<Building>(id) || type_field == fields.end() || x_field == fields.end() ||
        y_field == fields.end()) {
        return;
    }
    const auto type = parse_building_type(type_field->second);
    const auto x = text::parse<int>(x_field->second);
    const auto y = text::parse<int>(y_field->second);
    if (!type || !x || !y) {
        return;
    }
    make_building(registry, id, *find_construction(*type), TileCoord{*x, *y});
}

void ConstructionSiteCodec::write(const core::Registry& registry, core::EntityId id,
                                  Fields& fields) const {
    const ConstructionSite* site = registry.get<ConstructionSite>(id);
    if (site == nullptr) {
        return;
    }
    fields["construction.progress"] = text::format(site->progress);
}

void ConstructionSiteCodec::read(core::Registry& registry, core::EntityId id,
                                 const Fields& fields) const {
    if (!registry.has<Building>(id)) {
        return;
    }
    const auto progress = parse_float(fields, "construction.progress");
    if (!progress) {
        registry.remove<ConstructionSite>(id);
        return;
    }
    if (ConstructionSite* site = registry.get<ConstructionSite>(id)) {
        site->progress = *progress;
    }
}

void HealthCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const Health* health = registry.get<Health>(id);
    if (health == nullptr) {
        return;
    }
    fields["health.current"] = text::format(health->current);
}

void HealthCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    Health* health = registry.get<Health>(id);
    if (health == nullptr) {
        return;
    }
    const auto saved_text = fields.find("health.current");
    const auto saved = saved_text == fields.end() ? std::nullopt : text::parse<int>(saved_text->second);
    if (saved) {
        health->current = std::clamp(*saved, 1, health->max);
        return;
    }
    const ConstructionSite* site = registry.get<ConstructionSite>(id);
    health->current = site != nullptr ? site_health_for(*health, *site) : health->max;
}

void FuelCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const FuelTank* fuel = registry.get<FuelTank>(id);
    if (fuel == nullptr) {
        return;
    }
    fields["fuel.amount"] = text::format(fuel->amount());
}

void FuelCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    FuelTank* fuel = registry.get<FuelTank>(id);
    const auto saved_text = fields.find("fuel.amount");
    if (fuel == nullptr || saved_text == fields.end()) {
        return;
    }
    const auto saved = text::parse<int>(saved_text->second);
    if (!saved) {
        return;
    }
    fuel->tank.remove(items::Fuel, fuel->amount());
    fuel->tank.add(items::Fuel, std::max(0, *saved));
    fuel->burned = 0.0f;
}

void AiCommanderCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const AiCommander* commander = registry.get<AiCommander>(id);
    if (commander == nullptr) {
        return;
    }
    fields["aggressiveness"] = text::format(commander->aggressiveness);
    fields["conservativeness"] = text::format(commander->conservativeness);
}

void AiCommanderCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    AiCommander* commander = registry.get<AiCommander>(id);
    if (commander == nullptr) {
        return;
    }
    const auto read_trait = [&](const char* key, float& trait) {
        const auto saved_text = fields.find(key);
        if (saved_text == fields.end()) {
            return;
        }
        if (const auto saved = text::parse<float>(saved_text->second)) {
            trait = std::clamp(*saved, 0.0f, 1.0f);
        }
    };
    read_trait("aggressiveness", commander->aggressiveness);
    read_trait("conservativeness", commander->conservativeness);
}

void ProductionMethodCodec::write(const core::Registry& registry, core::EntityId id,
                                  Fields& fields) const {
    const auto* methods = registry.get<ProductionMethods>(id);
    if (methods == nullptr || methods->selected >= methods->methods.size()) {
        return;
    }
    fields["production.method"] = methods->methods[methods->selected].name;
}

void ProductionMethodCodec::read(core::Registry& registry, core::EntityId id,
                                 const Fields& fields) const {
    const auto* methods = registry.get<ProductionMethods>(id);
    const auto name = fields.find("production.method");
    if (methods == nullptr || name == fields.end()) {
        return;
    }
    if (const auto index = find_production_method(*methods, name->second)) {
        select_production_method(registry, id, *index);
    }
}

void AugmentsCodec::write(const core::Registry& registry, core::EntityId id, Fields& fields) const {
    const auto* skills = registry.get<PassiveSkills>(id);
    if (skills == nullptr) {
        return;
    }
    std::string names;
    for (const PassiveSkill& skill : skills->skills()) {
        if (!find_augment(skill.name)) {
            continue;
        }
        names += names.empty() ? skill.name : "," + skill.name;
    }
    if (!names.empty()) {
        fields["augments"] = names;
    }
}

void AugmentsCodec::read(core::Registry& registry, core::EntityId id, const Fields& fields) const {
    const auto saved = fields.find("augments");
    if (saved == fields.end()) {
        return;
    }
    std::string_view rest = saved->second;
    while (!rest.empty()) {
        const std::size_t comma = rest.find(',');
        const std::string_view name = rest.substr(0, comma);
        if (const auto augment = find_augment(name)) {
            install_augment(registry, id, *augment);
        }
        rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
    }
}

} // namespace world
