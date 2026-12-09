#pragma once

#include <optional>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/ai/api/ai_commands.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/ai/site_choice.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/items/item.hpp"
#include "scene/world/core/logistics_report.hpp"
#include "scene/world/core/terrain/terrain.hpp"
#include "scene/world/core/worker_report.hpp"

namespace world {

// A barracks that can recruit, with the weapons and the ammo it holds.
struct AiRecruiter {
    core::EntityId id = 0;
    int weapons = 0;
    int ammo = 0;
};

// A finished Augmentation Facility: the augments its stock pays for now, and how many soldiers
// hold an order to be augmented there (walking to it or under the knife).
struct AiAugmenter {
    core::EntityId id = 0;
    std::vector<Augment> affordable;
    int incoming = 0;
};

// A soldier on foot standing idle (no path, no order) that is not Synthetic yet, and its next augment.
struct AiAugmentable {
    core::EntityId soldier = 0;
    Augment next = Augment::DermalPlating;
};

// How many soldiers a faction has, how many of them carry no weapon, and how many hold a
// weapon but no ammo (dry).
struct AiSoldierCount {
    int total = 0;
    int unarmed = 0;
    int dry = 0;
};

// The faction's people against its jobs: workers are its Worker entities; jobs are the staffing
// of all its buildings plus its haulers (the builder reserve is not counted).
struct AiWorkforce {
    int workers = 0;
    int jobs = 0;
};

// All an AI sees of the world and everything it can do in it: the one door between its
// decisions and the registry, the bus, the terrain and the route network, so a decision can be
// tested against a fake. Queries return plain data (ids, counts, tiles), never registry
// references, and read the live world: send() applies a command at once, so the next query
// already sees what it changed (a fresh logistics report may count haulers sent a moment ago).
class AiWorld {
public:
    virtual ~AiWorld() = default;

    // Applies a command (publishes the request the systems handle).
    virtual void send(const AiCommand& command) = 0;

    // -- Factions --
    // Every faction played by an AI (one with an AiCommander), in faction order.
    virtual std::vector<FactionId> ai_factions() const = 0;
    // The centre tile of the faction's headquarters; none without one.
    virtual std::optional<TileCoord> home_of(FactionId faction) const = 0;

    // -- Economy --
    // How many buildings of the faction (finished or not) are of `type`, on `ore` for a mine.
    virtual int built_count(FactionId faction, BuildingType type, std::optional<TileType> ore) const = 0;
    // Whether the faction has a building under construction.
    virtual bool has_construction_site(FactionId faction) const = 0;
    // Whether the faction has a finished building that produces (its income).
    virtual bool has_producer(FactionId faction) const = 0;
    // Whether a building of `type` exists in the catalogue.
    virtual bool is_buildable(BuildingType type) const = 0;
    // Who pays for a building of `type` (see ai_payer()), 0 when none or the type is unknown.
    virtual core::EntityId payer_for(FactionId faction, BuildingType type) const = 0;
    // The first item of the cost of a building of `type` that the faction holds less of than the
    // cost asks, counting the inventories that may pay (see ai_payer()) together; none when it
    // holds every item in total (the cost may just be split across inventories) or the type is unknown.
    virtual std::optional<Item> lacking_cost(FactionId faction, BuildingType type) const = 0;
    // Gathers the cost of a building of `type`, spread over the faction's inventories, into its
    // commander's (see ai_gather_cost()) and returns the commander as the payer; 0 when it cannot.
    virtual core::EntityId gather_cost(FactionId faction, BuildingType type) = 0;
    // Whether the faction's generators could not feed its consumers plus a new `type` and keep
    // `margin` (a share) of their power free.
    virtual bool power_short(FactionId faction, BuildingType type, float margin) const = 0;
    // Whether the power its finished consumers draw already exceeds what its finished generators
    // give (a fuelled one counts only while it runs).
    virtual bool power_deficit(FactionId faction) const = 0;
    // Whether a finished fuelled generator of the faction still waits for its fuel.
    virtual bool generator_starving(FactionId faction) const = 0;
    // Whether the faction's workers could not fill every job plus a new `type`'s staffing.
    virtual bool workers_short(FactionId faction, BuildingType type) const = 0;
    // How much of `item` the faction's storages hold.
    virtual int stock_of(FactionId faction, Item item) const = 0;
    // How much room what `building` makes takes in the faction's storages, as a share of what
    // one good may fill (1 = all of it); none when it makes no stored good or without storages.
    virtual std::optional<float> product_fill(FactionId faction, core::EntityId building) const = 0;

    // The faction's workers against its jobs.
    virtual AiWorkforce workforce(FactionId faction) const = 0;
    // The share of all slots of the faction's storages that hold anything; none without storages.
    virtual std::optional<float> storage_fill(FactionId faction) const = 0;
    // The centre tile of a building; none when it is gone.
    virtual std::optional<TileCoord> building_tile(core::EntityId building) const = 0;
    // Tiles from `tile` to the faction's nearest finished supply point (a building with
    // Supply); none when it has none.
    virtual std::optional<int> supply_distance(FactionId faction, TileCoord tile) const = 0;

    // -- Workers and routes --
    // The faction's idle workers.
    virtual int idle_workers(FactionId faction) const = 0;
    // The faction's finished workplaces in registry order.
    virtual std::vector<WorkplaceEntry> workplaces(FactionId faction) const = 0;
    // The faction's logistic routes.
    virtual std::vector<LogisticEntry> routes(FactionId faction) const = 0;
    // Whether the building makes goods from inputs (a factory, as opposed to a mine).
    virtual bool is_factory(core::EntityId building) const = 0;
    // How haulers work a route to `destination`: Take from a mine, Both for a factory, Put
    // to what only receives.
    virtual HaulMode haul_mode(core::EntityId destination) const = 0;
    // Whether `destination` is a fuelled generator.
    virtual bool feeds_generator(core::EntityId destination) const = 0;
    // The ore a mine digs; none for anything else.
    virtual std::optional<Item> mine_ore(core::EntityId building) const = 0;

    // The faction's character (aggressiveness and conservativeness; the site weights are the
    // defaults).
    virtual AiPersonality personality(FactionId faction) const = 0;

    // -- Sites --
    // The free spots for a building of `type` (on `ore` for a mine) the faction could place,
    // best first by `personality`, leaving out what lies near a `cut_off` tile.
    virtual std::vector<TileCoord> candidate_sites(FactionId faction, BuildingType type,
                                                   std::optional<TileType> ore,
                                                   const std::vector<TileCoord>& cut_off,
                                                   const AiPersonality& personality) const = 0;
    // Whether the faction's workers can walk from its headquarters to `tile`.
    virtual bool can_walk_from_home(FactionId faction, TileCoord tile) const = 0;
    // The enemy building whose territory holds the centre of the faction's nearest node of
    // `ore`; 0 for none.
    virtual core::EntityId ore_blocker(FactionId faction, TileType ore) const = 0;

    // -- Fog of war --
    // Whether the faction has seen the chunk holding `tile` (it is explored or visible).
    virtual bool explored(FactionId faction, TileCoord tile) const = 0;
    // The centre of the unknown chunk nearest `from` (FogOfWar::nearest_unknown, up to
    // AiScoutRings), leaving out the chunks holding a tile of `skip`; none when there is none.
    virtual std::optional<TileCoord> unexplored_tile(FactionId faction, TileCoord from,
                                                     const std::vector<TileCoord>& skip) const = 0;

    // -- Military --
    virtual AiSoldierCount soldier_count(FactionId faction) const = 0;
    // The faction's finished barracks (with a stock) and the weapons each holds.
    virtual std::vector<AiRecruiter> recruiters(FactionId faction) const = 0;
    // The faction's armed soldiers, by id.
    virtual std::vector<core::EntityId> armed_soldiers(FactionId faction) const = 0;
    // The building to attack: `preferred` while it is a fair target, else the nearest; 0 for none.
    // Only buildings the faction knows of (sees or remembers through its fog) are targets.
    virtual core::EntityId attack_target(FactionId faction, core::EntityId preferred) const = 0;
    // The faction's finished Augmentation Facilities.
    virtual std::vector<AiAugmenter> augmenters(FactionId faction) const = 0;
    // The faction's idle soldiers that can still be augmented.
    virtual std::vector<AiAugmentable> augmentable_soldiers(FactionId faction) const = 0;
    // What the soldier is ordered to attack; 0 for nothing.
    virtual core::EntityId attack_order_of(core::EntityId soldier) const = 0;
    // Those of `soldiers` standing idle farther than the rally radius from the faction's home.
    virtual std::vector<core::EntityId> idle_far_from_home(FactionId faction,
                                                           const std::vector<core::EntityId>& soldiers) const = 0;
};

} // namespace world
