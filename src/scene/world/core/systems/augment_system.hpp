#pragma once

#include "core/registry.hpp"
#include "event/event_bus.hpp"
#include "scene/world/core/augments.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace world {

// How close (tiles from the footprint edge) a unit must stand to be augmented.
inline constexpr float AugmentReach = 1.0f;

// Whether the facility has power now (installs run only then; a facility that needs none is).
bool augmenter_powered(const core::Registry& registry, core::EntityId facility);

// Whether `stock` holds the whole cost of `augment`.
bool can_afford_augment(const SolidInventory& stock, Augment augment);

// The first soldier (lowest id) of `faction` standing at its facility with an AugmentOrder
// chosen there (the player's; arrived, facility finished): waiting for the player's choice or having its augment
// installed; 0 for none. What the augment panel shows.
core::EntityId augmenting_unit(const core::Registry& registry, FactionId faction);

// Installing augments at an Augmentation Facility (an Augmenter building).
// On UnitsAugmentRequested, each soldier on foot (takes_orders()) of the facility's faction that is not Synthetic yet
// gets an AugmentOrder and a path (around water and buildings) to a free tile beside it: its
// next_augment(), or none with `choose` (it then waits there until an AugmentChoiceRequested
// sets one). UnitsMoveRequested and AugmentCancelRequested drop the order. update(): a soldier
// with an order for an augment that stands within AugmentReach of the finished, powered
// facility counts AugmentSeconds there, then pays the augment's cost from the facility's stock
// and has it installed (install_augment()). Then an order chosen there (the player's) waits
// for the next choice, kept until cancelled or moved; any other is dropped. Nothing is
// installed when the stock cannot pay or the augment is held already. The order is also
// dropped when the facility is gone or unfinished, or when the soldier stopped out of reach
// (no path). Without power the time does not run. Everything passed must outlive it.
class AugmentSystem : public System {
public:
    AugmentSystem(core::Registry& registry, event::EventBus& bus, const Terrain& terrain);

    void update(float delta_time) override;

private:
    void order(const UnitsAugmentRequested& request);
    void choose(const AugmentChoiceRequested& request);

    core::Registry& registry_;
    const Terrain& terrain_;
    event::ScopedSubscription subscription_;
    event::ScopedSubscription move_subscription_;
    event::ScopedSubscription attack_subscription_;
    event::ScopedSubscription choice_subscription_;
    event::ScopedSubscription cancel_subscription_;
};

} // namespace world
