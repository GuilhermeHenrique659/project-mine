#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "scene/world/core/systems/shoot_system.hpp"
#include "scene/world/core/aiming.hpp"
#include "scene/world/core/components/player_weapons.hpp"
#include "core/registry.hpp"
#include "scene/world/core/ai/ai_bases.hpp"
#include "scene/world/core/components/owner.hpp"
#include "event/event_bus.hpp"
#include "game/fixed_step.hpp"
#include "game/save_game.hpp"
#include "input/input_handler.hpp"
#include "scene/scene.hpp"
#include "scene/world/core/camera.hpp"
#include "scene/world/core/construction/build_rules.hpp"
#include "scene/world/core/entities/entity_factory.hpp"
#include "scene/world/core/entities/player.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"
#include "scene/world/core/save/world_serializer.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/core/system.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace scene::world {

// Length of one simulation tick: the systems always advance by exactly this much.
inline constexpr float SimulationTick = 1.0f / 60.0f;

// How long (seconds) the line of a fired shot stays on screen.
inline constexpr float ShotTraceDuration = 0.2f;

// A shot that was just fired, for the view to draw: from the shooter to the target, `age`
// seconds ago.
struct ShotTrace {
    ::world::WorldPoint from;
    ::world::WorldPoint to;
    float age = 0.0f;
};

// State of the game being played: the save it came from and the simulation (an ECS
// registry with the player character). The simulation lives in core:: and ::world::
// and knows nothing about rendering; this model only drives it. Input reaches it through
// the handler injected in the constructor, read by the input system.
class WorldModel : public scene::Model {
public:
    // The bus receives the simulation events (::world::CharacterStateChanged) and the
    // input is read by the systems each update; both must outlive the model. `roll` decides
    // whether each shot hits (see ::world::ShootSystem).
    WorldModel(event::EventBus& bus, const input::InputHandler& input, game::SaveGame save,
               ::world::HitRoll roll = ::world::random_hit_roll());

    // The serializer and the systems refer to sibling members, so the model never moves.
    WorldModel(const WorldModel&) = delete;
    WorldModel& operator=(const WorldModel&) = delete;

    // Adds a frame's time and runs as many SimulationTicks as it completes (see
    // game::FixedStep); each tick first applies the requests queued since the last one,
    // then runs the systems in order.
    void update(float delta_time) override;

    // Opens or closes the pause. While paused update() does not run the simulation.
    void toggle_pause();
    bool is_paused() const { return paused_; }

    // Opens or closes the player menu (inventory). Ignored while paused; the simulation
    // keeps running while it is open.
    void toggle_player_menu();
    bool is_player_menu_open() const { return player_menu_open_; }
    void close_player_menu() { player_menu_open_ = false; }

    // Opens or closes the build bar of the HUD (B). Ignored while paused.
    void toggle_build_bar();
    bool is_build_bar_open() const { return build_bar_open_; }

    // Asks to place a building on a tile (::world::BuildRequested, published at the start of
    // the next tick); the build system builds it when the rules allow, paid by the player.
    void request_build(::world::BuildingType type, ::world::TileCoord tile);

    // Whether a construction can be built at all now (headquarters rule, uniqueness),
    // regardless of tile and cost: the build bar disables the others.
    ::world::BuildResult build_status(const ::world::Construction& construction) const;

    // Every rule for placing `construction` on `tile` now, paid by the player (the build
    // preview shows it).
    ::world::BuildResult placement_status(const ::world::Construction& construction,
                                          ::world::TileCoord tile) const;

    // Points the player at the construction site on `tile` (none = stops working; a tile
    // without a site also stops). The work itself happens in update(), only while the
    // player is within ::world::BuildReach of the site. Pausing or opening the player
    // menu stops the work.
    void work_on(std::optional<::world::TileCoord> tile);

    // Opens the item transfer with the finished building on `tile` when it has an
    // inventory, belongs to the player's faction and is within ::world::TransferReach of the
    // player; otherwise nothing.
    void open_transfer(::world::TileCoord tile);
    // The building the transfer is open with, 0 when closed. It closes by itself when the
    // player walks out of reach or the building is gone.
    core::EntityId transfer_target() const { return transfer_target_; }
    void close_transfer() { transfer_target_ = 0; }

    // Asks to move items between two inventories (::world::ItemTransferRequested, next tick).
    void request_transfer(core::EntityId from, core::EntityId to, ::world::Item item, int count);

    // Asks to send `count` idle workers to a production building, or with a negative count
    // to send that many of its workers back (::world::WorkerAssignmentRequested, next tick).
    void request_workers(core::EntityId building, int count);
    // Asks to recruit one soldier at a barracks (::world::SoldierRecruitRequested, next tick).
    void request_recruit(core::EntityId building);
    // Asks to refuel and re-arm the vehicle the player sits in from a supply within reach
    // (::world::VehicleResupplyRequested, next tick).
    void request_vehicle_resupply(core::EntityId vehicle);
    // Asks to set a building to make its production method `method`
    // (::world::ProductionMethodRequested, next tick).
    void request_production_method(core::EntityId building, std::size_t method);
    // Selects the soldiers drawn inside the screen rectangle spanned by `a` and `b` (in the
    // given projection), replacing the previous selection (::world::Selected).
    void select_units(const ::world::IsoProjection& projection, ::world::ScreenPoint a,
                      ::world::ScreenPoint b);
    // Deselects every unit.
    void clear_selection();
    // The units selected now, in entity order.
    std::vector<core::EntityId> selected_units() const;
    // Orders the selected units to walk to `goal` (::world::UnitsMoveRequested, next tick);
    // nothing without a selection.
    void order_move(::world::TileCoord goal);
    // Right-click order for the selection: onto a vehicle of the player's faction the others
    // get in (::world::UnitsBoardRequested); onto one of its Supply buildings (the barracks)
    // they go take a weapon and an ammo stack (::world::UnitsResupplyRequested); when `tile`
    // holds something to shoot (not one of them, not the player; a rival's vehicle or
    // building too), every selected unit keeps shooting it until it is destroyed
    // (::world::UnitsAttackRequested, next tick; only the armed ones fire); otherwise they
    // walk there (order_move()).
    void order_units(::world::TileCoord tile);
    // F: gets the player out of the vehicle it sits in (::world::VehicleExitRequested), or
    // into the nearest vehicle within ::world::BoardReach (::world::VehicleBoardRequested);
    // both next tick. Nothing when neither applies. Inside, the player drives the vehicle
    // and shoot_at() fires its weapon.
    void toggle_vehicle();
    // The vehicles the Unload button acts on: the selected ones and the one the player sits
    // in, when they carry at least one passenger other than the player; in entity order.
    std::vector<core::EntityId> unloadable_vehicles() const;
    // Asks every unit inside those vehicles to get out (::world::VehicleUnloadRequested per
    // vehicle, next tick); the player stays in.
    void unload_vehicles();
    // The player shoots at what is on `tile` (::world::shootable_at, ::world::ShotRequested,
    // next tick). Nothing when the tile holds no target; the ShootSystem then fires only
    // when the player has a weapon and ammo and the target is within range.
    void shoot_at(::world::TileCoord tile);
    // The player aims at world point `at` (right button held): aim_preview() shows the shot
    // and fire_aimed() fires it. Kept until stop_aiming().
    void aim(::world::WorldPoint at) { aim_ = at; }
    void stop_aiming() { aim_.reset(); }
    bool is_aiming() const { return aim_.has_value(); }
    // Where what the player shoots with (its equipped gun, or the weapon of the vehicle it
    // drives; ::world::aimed_weapon_of) would shoot now (::world::trace_pellets): one pellet
    // per line, with what it would hit. Empty when not aiming or when that weapon is not
    // aimed (the artillery).
    std::vector<::world::Pellet> aim_preview() const;
    // Where the shell of the blast weapon the player drives (the artillery) would land, aimed
    // as it is now (::world::blast_preview); empty when not aiming or not driving one.
    std::optional<::world::BlastPreview> blast_preview() const;
    // Left button while aiming: fires the equipped gun, or the weapon of the vehicle the
    // player drives (the tank's cannon), towards the aim (::world::AimedShotRequested, next
    // tick); a lobbing vehicle weapon (the artillery) fires at what is on the aimed tile
    // (shoot_at()) instead. Nothing when not aiming.
    void fire_aimed();
    // Q / E: takes the shotgun or the handgun in hand (::world::WeaponEquipRequested, next tick).
    void equip(::world::PlayerWeapon weapon);
    // The weapon the player holds.
    ::world::PlayerWeapon equipped_weapon() const;
    // Space: the player dodges (::world::DodgeRequested, next tick) the way it walks, else
    // towards the aim, else the way it faces. Nothing inside a vehicle.
    void dodge();
    // The shots fired in the last ShotTraceDuration seconds, oldest first.
    const std::vector<ShotTrace>& shot_traces() const { return shot_traces_; }
    // Asks to make `count` idle workers haulers of a logistic route in `mode`, or with a
    // negative count to send that many of its haulers back (::world::HaulersRequested,
    // next tick).
    void request_haulers(::world::RouteKey route, ::world::HaulMode mode, int count);
    // Asks to switch every hauler of a logistic route to `mode` (next tick).
    void request_haul_mode(::world::RouteKey route, ::world::HaulMode mode);
    // One more (delta 1) or one less (-1) truck, with a worker driving it, on a logistic
    // route, carrying in `mode` (see RouteTruckSystem).
    void request_route_trucks(::world::RouteKey route, ::world::HaulMode mode, int delta);

    // Developer tools (F3): a panel of cheats over the world. Ignored while paused; the
    // simulation keeps running while it is open.
    void toggle_dev_tools();
    bool is_dev_tools_open() const { return dev_tools_open_; }
    void close_dev_tools() { dev_tools_open_ = false; }
    // The world map (M), over the world while playing. Does not open while paused.
    void toggle_map();
    bool is_map_open() const { return map_open_; }
    // How fast the simulation runs: each update() advances delta_time * scale (1 = normal).
    // A scale that is not positive is ignored.
    void set_time_scale(float scale);
    float time_scale() const { return time_scale_; }
    // The cheats below are queued like any player request (next tick), see
    // ::world::DevSystem. Items go into the player's inventory.
    void dev_add_items(::world::ItemType item, int count);
    // Spawns `archetype` beside the player (beside its vehicle when inside one): of the
    // player's faction, or with `enemy` of ::world::rival_faction(); a `crewed` vehicle comes
    // with an armed soldier inside.
    void dev_spawn(const std::string& archetype, const std::string& label, bool enemy,
                   bool crewed);
    // Restores the player's health.
    void dev_heal();
    // God mode: the player takes no damage (on foot: a vehicle it drives is not covered).
    // god_mode() reads a pending request at once, so a checkbox showing it does not flip
    // back until the next tick applies it.
    void set_god_mode(bool enabled);
    bool god_mode() const;
    // Finishes every construction site of the player's faction at once.
    void dev_finish_construction();
    // The character of each AI faction (its commander's traits), by faction.
    std::vector<::world::AiTraits> ai_traits() const;
    // Sets an AI faction's aggressiveness and conservativeness (the system clamps them to 0..1).
    void dev_ai_personality(::world::FactionId faction, float aggressiveness, float conservativeness);

    // The "back" action (Esc): closes the transfer, the player menu or the dev tools when
    // one is open (in that order), otherwise opens or closes the pause.
    void cancel();

    // Everything that has to be written to disk to continue this game later: the save's
    // header plus a snapshot of the persistent entities as they are now.
    game::SaveGame save_game() const;

    // Name, creation time and seed only, without snapshotting the entities.
    const game::SaveGame& save_header() const { return save_; }

    // Read-only access to the simulation for the view.
    const core::Registry& registry() const { return registry_; }
    core::EntityId player_id() const { return player_; }
    // The faction this model plays: the player character's. What the screen lists (power,
    // workers, logistics) and what the player may select or use belongs to it; nothing in
    // the simulation assumes which faction that is.
    ::world::FactionId faction() const;

    // The ground of this world, generated from the save's seed.
    const ::world::Terrain& terrain() const { return terrain_; }

    // Where the view is centred: it follows the player.
    const ::world::Camera& camera() const { return camera_; }

    // What each faction sees, has explored or ignores of the map (chunks).
    const ::world::FogOfWar& fog() const { return fog_; }

    // The precomputed routes between buildings (entities follow them with a RouteFollower).
    const ::world::RouteNetwork& routes() const { return routes_; }

    // Zooms the camera by mouse wheel notches (positive = in). Ignored while paused and
    // while a transfer is open (the wheel scrolls the building panel then).
    void zoom_camera(float steps);

private:
    // From what the player shoots with (player_shooter()) to the aim; empty when not aiming.
    std::optional<::world::WorldPoint> aim_direction() const;
    // What the player shoots with: the vehicle it sits in, else the player itself.
    core::EntityId player_shooter() const;

    // Queues a player request; it is published on the bus at the start of the next tick, so
    // the simulation only changes inside a tick, in system order.
    template <typename E>
    void enqueue(E request) {
        pending_.push_back([request](event::EventBus& bus) { bus.publish(request); });
    }
    void run_tick();

    event::EventBus& bus_;
    // Header data only (name, creation time, seed); the entities live in registry_.
    game::SaveGame save_;
    ::world::Terrain terrain_;
    // Declared before registry_ and used by the constructor to fill it.
    ::world::EntityFactory factory_;
    ::world::WorldSerializer serializer_;
    core::Registry registry_;
    core::EntityId player_ = 0;
    ::world::FogOfWar fog_;
    ::world::Camera camera_;
    // Routes between buildings (headquarters -> each building); rebuilt by the RouteSystem.
    ::world::RouteNetwork routes_{::world::default_route_planner()};
    // Declared after registry_ and bus_, which the systems refer to, so they are destroyed first.
    std::vector<std::unique_ptr<::world::System>> systems_;
    game::FixedStep clock_{SimulationTick};
    std::vector<std::function<void(event::EventBus&)>> pending_;
    bool paused_ = false;
    bool player_menu_open_ = false;
    bool build_bar_open_ = false;
    bool dev_tools_open_ = false;
    bool map_open_ = false;
    float time_scale_ = 1.0f;
    // The last set_god_mode() not yet applied by a tick.
    std::optional<bool> god_mode_requested_;
    core::EntityId transfer_target_ = 0;
    std::vector<ShotTrace> shot_traces_;
    event::ScopedSubscription shot_subscription_;
    event::ScopedSubscription aimed_shot_subscription_;
    std::optional<::world::WorldPoint> aim_;
};

} // namespace scene::world
