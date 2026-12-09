#pragma once

#include "scene/world/core/components/character.hpp"
#include "scene/world/core/save/component_codec.hpp"

namespace world {

// "position.x" / "position.y".
class PositionCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// The state a character is saved in: movement intent is not saved, so Moving and
// Running are written as Idle and a loaded character stands still.
CharacterState saved_state(CharacterState state);

// "state".
class CharacterCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "owner" = the number of the entity's faction, "0" for none; written for every saved
// entity, so a save without it predates factions: its entities are read as PlayerFaction
// (a single-player game had no other side). An unreadable value keeps the default.
class OwnerCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "player" = "1".
class PlayerControlledCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "inventory.<slot>" = "<ItemType>:<count>" for each filled slot, e.g. "inventory.3" =
// "IronOre:50", so empty slots between stacks survive a load. On read, an entry with an
// unknown item, a slot outside the capacity or a count <= 0 or above the item's max stack
// is skipped.
class InventoryCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "building.type" (save key of the BuildingType), "building.x" / "building.y" (its tile).
// On read, a valid record re-places the building (position and site from the catalog).
class BuildingCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "production.method": the name of a building's selected production method. On read it
// selects that method again (select_production_method()); an unknown or unavailable name
// keeps the catalog default.
class ProductionMethodCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "augments": the augments a unit holds (their skill names, comma separated; see
// augments.hpp). On read each known name is installed again (install_augment(), which also
// raises the Health max), so it must run before the HealthCodec; unknown names are skipped.
// Other passive skills are not saved.
class AugmentsCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "construction.progress" while a building is unfinished. On read (buildings only), a
// missing value means it was finished, so the site is removed; the effort comes from the
// catalog, not the save.
class ConstructionSiteCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "health.current". On read it is clamped to [1, max] (the max comes from the entity's
// defaults). Without it a finished building or a unit keeps full health and an unfinished
// site gets the health its saved progress implies (site_health_for), so this codec goes
// after the building and construction codecs.
class HealthCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "fuel.amount": the Fuel left in a vehicle's FuelTank (capped by the tank's capacity). The
// capacity and burn rate come from the vehicle's spec, and the part of a unit already
// burned is not saved. Without it the tank stays full.
class FuelCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "aggressiveness" and "conservativeness" (0..1) of an AI commander; read clamped to 0..1, a
// missing one keeps what the commander has (0.5 for an old save).
class AiCommanderCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// "worker.state" ("Idle" / "Working") and, by building tile, "worker.workplace.x/y",
// "worker.site.x/y" and "worker.route.x/y" + "worker.route.forward" ("1" / "0") for the
// route being walked. On read the tiles become a PendingWorkerLinks the WorkerSystem
// resolves; a missing building then leaves the worker idle.
class WorkerCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// A hauler's route by building tile, "hauler.from.x/y" (the storage) and "hauler.to.x/y",
// with "hauler.mode" ("Take" / "Put"), "hauler.joined" and "hauler.forward" ("1" / "0").
// On read they become a PendingHaulerLinks the HaulSystem resolves. (The WorkerCodec does
// not save a hauler's walked route: the hauler fields restore it.)
class HaulerCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

// A route truck's route by building tile, "truck.from.x/y" (the storage) and "truck.to.x/y",
// with "truck.mode" ("Take" / "Put" / "Both") and "truck.leg" ("ToStorage" / "ToDestination")
// and "truck.busy" (seconds left loading or unloading; missing = 0).
// On read they become a PendingTruckLinks the RouteTruckSystem resolves. The driver (a
// passenger) is not saved: the loaded truck asks for an idle worker again.
class RouteTruckCodec : public ComponentCodec {
public:
    void write(const core::Registry& registry, core::EntityId id, Fields& fields) const override;
    void read(core::Registry& registry, core::EntityId id, const Fields& fields) const override;
};

} // namespace world
