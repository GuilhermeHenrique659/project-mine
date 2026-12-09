#pragma once

#include <algorithm>
#include <map>
#include <optional>
#include <variant>
#include <vector>

#include "scene/world/core/ai/api/ai_world.hpp"

namespace test {

// An AiWorld with fixed answers and a record of the commands sent, so a decision can be
// tested without a registry. Every field is what the matching query returns.
class FakeAiWorld : public world::AiWorld {
public:
    std::vector<world::AiCommand> sent;

    std::optional<world::TileCoord> home{world::TileCoord{0, 0}};
    int built = 0;
    bool construction_site = false;
    bool producer = true;
    core::EntityId payer = 1;
    std::vector<world::TileCoord> sites;
    // The sites of a type (candidate_sites); a type not listed falls back to `sites`.
    std::map<world::BuildingType, std::vector<world::TileCoord>> sites_by_type;
    int idle = 0;
    world::AiSoldierCount soldiers{};
    std::vector<world::AiRecruiter> barracks;
    std::vector<core::EntityId> armed;
    std::vector<world::AiAugmenter> facilities;
    std::vector<world::AiAugmentable> augmentable;
    core::EntityId target = 0;
    std::map<core::EntityId, core::EntityId> orders;
    mutable int site_queries = 0;
    world::AiPersonality personality_value{};
    // Unknown tiles nearest first (unexplored_tile() gives the first not skipped); the others
    // are explored.
    std::vector<world::TileCoord> unknown;
    // The soldiers idle_far_from_home() returns (those among the ones asked about).
    std::vector<core::EntityId> far_idle;
    // The share of power left free; power_short() is true for a margin above it.
    float power_free = 1.0f;

    template <typename Command>
    std::vector<Command> sent_of() const {
        std::vector<Command> found;
        for (const world::AiCommand& command : sent) {
            if (const auto* match = std::get_if<Command>(&command)) {
                found.push_back(*match);
            }
        }
        return found;
    }

    void send(const world::AiCommand& command) override { sent.push_back(command); }
    std::vector<world::FactionId> ai_factions() const override { return {world::FactionId{2}}; }
    std::optional<world::TileCoord> home_of(world::FactionId) const override { return home; }
    // How many of a type exist (built_count); a type not listed counts `built`.
    std::map<world::BuildingType, int> built_by_type;
    int built_count(world::FactionId, world::BuildingType type, std::optional<world::TileType>) const override {
        const auto found = built_by_type.find(type);
        return found == built_by_type.end() ? built : found->second;
    }
    bool has_construction_site(world::FactionId) const override { return construction_site; }
    bool has_producer(world::FactionId) const override { return producer; }
    // The types the catalogue lacks (is_buildable() is false for them).
    std::vector<world::BuildingType> unbuildable;
    bool is_buildable(world::BuildingType type) const override {
        return std::find(unbuildable.begin(), unbuildable.end(), type) == unbuildable.end();
    }
    // The payer of a type (payer_for); a type not listed falls back to `payer`.
    std::map<world::BuildingType, core::EntityId> payer_by_type;
    core::EntityId payer_for(world::FactionId, world::BuildingType type) const override {
        const auto found = payer_by_type.find(type);
        return found == payer_by_type.end() ? payer : found->second;
    }
    // The first lacking cost item of a type (lacking_cost); a type not listed lacks nothing.
    std::map<world::BuildingType, world::Item> lacking_by_type;
    std::optional<world::Item> lacking_cost(world::FactionId, world::BuildingType type) const override {
        const auto found = lacking_by_type.find(type);
        return found == lacking_by_type.end() ? std::nullopt : std::optional<world::Item>(found->second);
    }
    // What gather_cost returns (the payer once the cost is gathered; 0 = it cannot be).
    core::EntityId gathered = 0;
    core::EntityId gather_cost(world::FactionId, world::BuildingType) override { return gathered; }
    // The types the faction could not power even with no margin kept (power_short).
    std::vector<world::BuildingType> unpowered;
    bool power_short(world::FactionId, world::BuildingType type, float margin) const override {
        if (margin <= 0.0f && std::find(unpowered.begin(), unpowered.end(), type) != unpowered.end()) {
            return true;
        }
        return margin > power_free;
    }
    // Whether the demand exceeds the running supply (power_deficit).
    bool deficit = false;
    bool power_deficit(world::FactionId) const override { return deficit; }
    // Whether a fuelled generator waits for its fuel (generator_starving).
    bool starving = false;
    bool generator_starving(world::FactionId) const override { return starving; }
    bool workers_short(world::FactionId, world::BuildingType) const override { return false; }
    // The stock of a good (stock_of); a good not listed falls back to ore_stock / ammo_stock.
    std::map<world::ItemType, int> stock;
    int stock_of(world::FactionId, world::Item item) const override {
        const auto found = stock.find(item.type);
        if (found != stock.end()) {
            return found->second;
        }
        return item.type == world::ItemType::Ammo ? ammo_stock : ore_stock;
    }
    // The stock of any other good (the mines' ore).
    int ore_stock = 0;
    // The ore each mine digs (mine_ore); a workplace not listed is not a mine.
    std::map<core::EntityId, world::Item> mine_ores;
    // The ammo the faction's storages hold.
    int ammo_stock = 0;
    std::optional<float> product_fill(world::FactionId, core::EntityId) const override { return std::nullopt; }
    world::AiWorkforce workforce_value{};
    world::AiWorkforce workforce(world::FactionId) const override { return workforce_value; }
    std::optional<float> storage_fill_value;
    std::optional<float> storage_fill(world::FactionId) const override { return storage_fill_value; }
    // The centre tile of every building (building_tile); a building not listed is gone.
    std::map<core::EntityId, world::TileCoord> building_tiles;
    std::optional<world::TileCoord> building_tile(core::EntityId building) const override {
        const auto found = building_tiles.find(building);
        if (found == building_tiles.end()) {
            return std::nullopt;
        }
        return found->second;
    }
    std::optional<int> supply_distance_value;
    std::optional<int> supply_distance(world::FactionId, world::TileCoord) const override {
        return supply_distance_value;
    }
    int idle_workers(world::FactionId) const override { return idle; }
    std::vector<world::WorkplaceEntry> workplace_list;
    std::vector<world::WorkplaceEntry> workplaces(world::FactionId) const override { return workplace_list; }
    std::vector<world::LogisticEntry> route_list;
    std::vector<world::LogisticEntry> routes(world::FactionId) const override { return route_list; }
    // The factories (is_factory).
    std::vector<core::EntityId> factories;
    bool is_factory(core::EntityId building) const override {
        return std::find(factories.begin(), factories.end(), building) != factories.end();
    }
    world::HaulMode haul_mode(core::EntityId) const override { return world::HaulMode::Take; }
    bool feeds_generator(core::EntityId) const override { return false; }
    std::optional<world::Item> mine_ore(core::EntityId building) const override {
        const auto found = mine_ores.find(building);
        if (found == mine_ores.end()) {
            return std::nullopt;
        }
        return found->second;
    }
    std::vector<world::TileCoord> candidate_sites(world::FactionId, world::BuildingType type,
                                                  std::optional<world::TileType>,
                                                  const std::vector<world::TileCoord>&,
                                                  const world::AiPersonality&) const override {
        ++site_queries;
        const auto found = sites_by_type.find(type);
        return found == sites_by_type.end() ? sites : found->second;
    }
    world::AiPersonality personality(world::FactionId) const override { return personality_value; }
    bool can_walk_from_home(world::FactionId, world::TileCoord) const override { return true; }
    core::EntityId ore_blocker(world::FactionId, world::TileType) const override { return 0; }
    world::AiSoldierCount soldier_count(world::FactionId) const override { return soldiers; }
    std::vector<world::AiRecruiter> recruiters(world::FactionId) const override { return barracks; }
    std::vector<core::EntityId> armed_soldiers(world::FactionId) const override { return armed; }
    std::vector<world::AiAugmenter> augmenters(world::FactionId) const override { return facilities; }
    std::vector<world::AiAugmentable> augmentable_soldiers(world::FactionId) const override { return augmentable; }
    core::EntityId attack_target(world::FactionId, core::EntityId) const override { return target; }
    core::EntityId attack_order_of(core::EntityId soldier) const override {
        const auto order = orders.find(soldier);
        return order == orders.end() ? 0 : order->second;
    }
    std::vector<core::EntityId> idle_far_from_home(world::FactionId,
                                                   const std::vector<core::EntityId>& asked) const override {
        std::vector<core::EntityId> found;
        for (const core::EntityId id : asked) {
            if (std::find(far_idle.begin(), far_idle.end(), id) != far_idle.end()) {
                found.push_back(id);
            }
        }
        return found;
    }
    bool explored(world::FactionId, world::TileCoord tile) const override {
        return std::find(unknown.begin(), unknown.end(), tile) == unknown.end();
    }
    std::optional<world::TileCoord> unexplored_tile(world::FactionId, world::TileCoord,
                                                    const std::vector<world::TileCoord>& skip) const override {
        for (const world::TileCoord tile : unknown) {
            if (std::find(skip.begin(), skip.end(), tile) == skip.end()) {
                return tile;
            }
        }
        return std::nullopt;
    }
};

} // namespace test
