#pragma once

#include "event/event_bus.hpp"
#include "scene/world/core/ai/api/ai_world.hpp"
#include "scene/world/core/ai/threat_map.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// The AiWorld of the real game: reads the registry, the terrain and the route network, and
// publishes the AI's commands on the bus. Owns the ThreatMap, rebuilt by refresh().
// Everything passed must outlive it.
class RegistryAiWorld : public AiWorld {
public:
    // With a fog, what the AI learns of other factions goes through it (targets, blockers,
    // threats); without one it sees the whole map and has nothing to explore.
    RegistryAiWorld(core::Registry& registry, event::EventBus& bus, const Terrain& terrain,
                    const RouteNetwork& network, const FogOfWar* fog = nullptr);

    // Rebuilds what is cached between queries (the threat map): once per decision tick.
    void refresh();

    void send(const AiCommand& command) override;

    std::vector<FactionId> ai_factions() const override;
    AiPersonality personality(FactionId faction) const override;
    std::optional<TileCoord> home_of(FactionId faction) const override;

    int built_count(FactionId faction, BuildingType type, std::optional<TileType> ore) const override;
    bool has_construction_site(FactionId faction) const override;
    bool has_producer(FactionId faction) const override;
    bool is_buildable(BuildingType type) const override;
    core::EntityId payer_for(FactionId faction, BuildingType type) const override;
    bool power_short(FactionId faction, BuildingType type, float margin) const override;
    bool power_deficit(FactionId faction) const override;
    bool generator_starving(FactionId faction) const override;
    bool workers_short(FactionId faction, BuildingType type) const override;
    std::optional<Item> lacking_cost(FactionId faction, BuildingType type) const override;
    core::EntityId gather_cost(FactionId faction, BuildingType type) override;
    int stock_of(FactionId faction, Item item) const override;
    std::optional<float> product_fill(FactionId faction, core::EntityId building) const override;

    AiWorkforce workforce(FactionId faction) const override;
    std::optional<float> storage_fill(FactionId faction) const override;
    std::optional<TileCoord> building_tile(core::EntityId building) const override;
    std::optional<int> supply_distance(FactionId faction, TileCoord tile) const override;

    int idle_workers(FactionId faction) const override;
    std::vector<WorkplaceEntry> workplaces(FactionId faction) const override;
    std::vector<LogisticEntry> routes(FactionId faction) const override;
    bool is_factory(core::EntityId building) const override;
    HaulMode haul_mode(core::EntityId destination) const override;
    bool feeds_generator(core::EntityId destination) const override;
    std::optional<Item> mine_ore(core::EntityId building) const override;

    std::vector<TileCoord> candidate_sites(FactionId faction, BuildingType type, std::optional<TileType> ore,
                                           const std::vector<TileCoord>& cut_off,
                                           const AiPersonality& personality) const override;
    bool can_walk_from_home(FactionId faction, TileCoord tile) const override;
    core::EntityId ore_blocker(FactionId faction, TileType ore) const override;

    bool explored(FactionId faction, TileCoord tile) const override;
    std::optional<TileCoord> unexplored_tile(FactionId faction, TileCoord from,
                                             const std::vector<TileCoord>& skip) const override;

    AiSoldierCount soldier_count(FactionId faction) const override;
    std::vector<AiRecruiter> recruiters(FactionId faction) const override;
    std::vector<core::EntityId> armed_soldiers(FactionId faction) const override;
    std::vector<AiAugmenter> augmenters(FactionId faction) const override;
    std::vector<AiAugmentable> augmentable_soldiers(FactionId faction) const override;
    core::EntityId attack_target(FactionId faction, core::EntityId preferred) const override;
    core::EntityId attack_order_of(core::EntityId soldier) const override;
    std::vector<core::EntityId> idle_far_from_home(FactionId faction,
                                                   const std::vector<core::EntityId>& soldiers) const override;

private:
    // Slots of the faction's storages: how many there are and how many hold `item` (any item when none).
    struct SlotCount {
        std::size_t slots = 0;
        std::size_t taken = 0;
    };
    SlotCount storage_slots(FactionId faction, std::optional<Item> item) const;
    std::optional<float> stock_fill(FactionId faction, Item item) const;
    std::optional<Item> product_of(core::EntityId building) const;
    bool has_walkway(TileCoord origin, TileSize size) const;
    std::vector<TileCoord> outpost_sites(FactionId faction, const Construction& construction) const;

    core::Registry& registry_;
    event::EventBus& bus_;
    const Terrain& terrain_;
    const RouteNetwork& network_;
    const FogOfWar* fog_; // not owned; null = no fog
    ThreatMap threats_;
};

} // namespace world
