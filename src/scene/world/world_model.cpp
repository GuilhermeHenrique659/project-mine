#include "scene/world/world_model.hpp"

#include "scene/world/core/fog/fog_save.hpp"
#include "scene/world/core/systems/fog_system.hpp"

#include <algorithm>
#include <iterator>
#include <cmath>

#include "scene/world/core/ai/ai_bases.hpp"
#include "scene/world/core/ai/ai_system.hpp"
#include "scene/world/core/systems/guard_system.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/builder.hpp"
#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/components/player_controlled.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/events/building_events.hpp"
#include "scene/world/core/events/item_transfer_requested.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/events/military_events.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/occupancy.hpp"
#include "scene/world/core/systems/build_system.hpp"
#include "scene/world/core/systems/inventory_transfer_system.hpp"
#include "scene/world/core/systems/power_system.hpp"
#include "scene/world/core/systems/pipe_flow_system.hpp"
#include "scene/world/core/systems/item_production_system.hpp"
#include "scene/world/core/systems/unit_production_system.hpp"
#include "scene/world/core/systems/production_method_system.hpp"
#include "scene/world/core/systems/recruit_system.hpp"
#include "scene/world/core/systems/dev_system.hpp"
#include "scene/world/core/systems/shoot_system.hpp"
#include "scene/world/core/systems/aimed_fire_system.hpp"
#include "scene/world/core/systems/dodge_system.hpp"
#include "scene/world/core/components/dodge.hpp"
#include "scene/world/core/components/facing.hpp"
#include "scene/world/core/components/mover.hpp"
#include "scene/world/core/events/combat_events.hpp"
#include "scene/world/core/targeting.hpp"
#include "scene/world/core/systems/camera_follow_system.hpp"
#include "scene/world/core/systems/character_move_system.hpp"
#include "scene/world/core/systems/haul_system.hpp"
#include "scene/world/core/systems/route_truck_system.hpp"
#include "scene/world/core/systems/player_input_system.hpp"
#include "scene/world/core/systems/route_follow_system.hpp"
#include "scene/world/core/components/selected.hpp"
#include "scene/world/core/selection.hpp"
#include "scene/world/core/systems/move_order_system.hpp"
#include "scene/world/core/systems/resupply_system.hpp"
#include "scene/world/core/systems/path_follow_system.hpp"
#include "scene/world/core/systems/unit_traffic_system.hpp"
#include "scene/world/core/systems/route_system.hpp"
#include "scene/world/core/systems/worker_system.hpp"
#include "scene/world/core/systems/vehicle_drive_system.hpp"
#include "scene/world/core/systems/vehicle_move_system.hpp"
#include "scene/world/core/systems/vehicle_system.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/vehicle.hpp"
#include "scene/world/core/events/vehicle_events.hpp"

namespace scene::world {

WorldModel::WorldModel(event::EventBus& bus, const input::InputHandler& input,
                       game::SaveGame save, ::world::HitRoll roll)
    : bus_(bus),
      save_(std::move(save)),
      terrain_(save_.seed),
      factory_(::world::make_entity_factory()),
      serializer_(::world::make_world_serializer(factory_)) {
    ::world::track_buildings(registry_);
    // The fog records are not entities: take them out before restoring the rest.
    ::world::restore_fog(fog_, save_.entities);
    std::erase_if(save_.entities, [](const game::EntityRecord& record) {
        return record.archetype == ::world::FogArchetype;
    });
    serializer_.restore(registry_, save_.entities);
    save_.entities.clear();
    player_ = ::world::find_player(registry_);
    if (player_ == 0) {
        player_ = ::world::spawn_new_player(registry_, factory_, ::world::PlayerFaction);
        // A new game: the rival bases are founded far away, built on the first tick like any
        // other building (a loaded game already has them).
        for (const ::world::BuildRequested& request :
             ::world::start_ai_bases(registry_, factory_, terrain_, ::world::AiBaseCount)) {
            enqueue(request);
        }
    }
    shot_subscription_ = event::subscribe_scoped<::world::ShotFired>(
        bus_, [this](const ::world::ShotFired& shot) {
            const auto* from = registry_.get<::world::Position>(shot.shooter);
            const auto* to = registry_.get<::world::Position>(shot.target);
            if (from == nullptr || to == nullptr) {
                return;
            }
            shot_traces_.push_back({from->point, to->point, 0.0f});
        });
    aimed_shot_subscription_ = event::subscribe_scoped<::world::AimedShotFired>(
        bus_, [this](const ::world::AimedShotFired& shot) {
            for (const ::world::WorldPoint end : shot.ends) {
                shot_traces_.push_back({shot.from, end, 0.0f});
            }
        });
    // Only the player and soldiers shoot (a saved player is armed here too). The player also
    // carries its two aimed guns and can dodge; none of it is saved.
    registry_.add(player_, ::world::Shooter{});
    registry_.add(player_, ::world::Loadout{});
    registry_.add(player_, ::world::Dodger{});
    // Order matters: input writes the direction that movement then reads.
    systems_.push_back(std::make_unique<::world::PlayerInputSystem>(registry_, input));
    // A dash overrides the walk the input just asked for, before movement reads it.
    systems_.push_back(std::make_unique<::world::DodgeSystem>(registry_, bus_, &terrain_));
    // Routes are recomputed only on the first frame and after a building is placed; the
    // followers then steer along them, before movement reads their direction.
    systems_.push_back(
        std::make_unique<::world::RouteSystem>(registry_, bus_, terrain_, routes_));
    // Workers spawn with the headquarters and take free construction sites, then follow
    // the route to them.
    systems_.push_back(std::make_unique<::world::WorkerSystem>(registry_, bus_, factory_, terrain_));
    // The AI decides on this tick's routes and workers, knowing of the other factions only
    // what its fog of war shows; its requests are applied at once by
    // their systems' subscribers, like the player's queued ones.
    systems_.push_back(std::make_unique<::world::AiSystem>(registry_, bus_, terrain_, routes_,
                                                             ::world::ai_opening(), &fog_));
    systems_.push_back(std::make_unique<::world::RecruitSystem>(registry_, bus_, factory_, terrain_));
    // The developer tools (F3) only react to their requests, published before the systems run.
    systems_.push_back(std::make_unique<::world::DevSystem>(registry_, bus_, factory_, terrain_));
    // Switches what a factory makes before production runs this tick.
    systems_.push_back(std::make_unique<::world::ProductionMethodSystem>(registry_, bus_));
    // Guards pick their targets just before the shots of this tick are fired.
    systems_.push_back(std::make_unique<::world::GuardSystem>(registry_));
    systems_.push_back(std::make_unique<::world::ShootSystem>(registry_, bus_, std::move(roll)));
    systems_.push_back(std::make_unique<::world::AimedFireSystem>(registry_, bus_));
    // Move orders give the soldiers a path of their own, walked like a route.
    systems_.push_back(std::make_unique<::world::MoveOrderSystem>(registry_, bus_, terrain_));
    systems_.push_back(std::make_unique<::world::ResupplySystem>(registry_, bus_, terrain_));
    systems_.push_back(std::make_unique<::world::RouteFollowSystem>(registry_, routes_));
    systems_.push_back(std::make_unique<::world::PathFollowSystem>(registry_));
    systems_.push_back(std::make_unique<::world::UnitTrafficSystem>(registry_));
    systems_.push_back(std::make_unique<::world::VehicleDriveSystem>(registry_));
    systems_.push_back(std::make_unique<::world::CharacterMoveSystem>(registry_, bus_, &terrain_));
    systems_.push_back(std::make_unique<::world::VehicleMoveSystem>(registry_, &terrain_));
    // After movement, so passengers (and the camera on the player) are where their vehicle went.
    systems_.push_back(std::make_unique<::world::VehicleSystem>(registry_, bus_, terrain_));
    systems_.push_back(std::make_unique<::world::HaulSystem>(registry_, bus_, routes_));
    // After the VehicleSystem: it reads who sits in each truck and sends it on its way.
    systems_.push_back(std::make_unique<::world::RouteTruckSystem>(registry_, bus_, routes_));
    // After movement, so the camera is on the player's new position.
    systems_.push_back(std::make_unique<::world::CameraFollowSystem>(registry_, camera_));
    // Builds on BuildRequested (paid by the player), then advances the construction sites.
    systems_.push_back(
        std::make_unique<::world::BuildSystem>(registry_, bus_, terrain_, factory_));
    systems_.push_back(std::make_unique<::world::ConstructionWorkSystem>(registry_, bus_));
    systems_.push_back(std::make_unique<::world::InventoryTransferSystem>(registry_, bus_));
    systems_.push_back(std::make_unique<::world::PowerSystem>(registry_));
    systems_.push_back(std::make_unique<::world::ItemProductionSystem>(registry_, terrain_));
    systems_.push_back(
        std::make_unique<::world::UnitProductionSystem>(registry_, terrain_, factory_));
    systems_.push_back(std::make_unique<::world::PipeFlowSystem>(registry_, bus_));
    // Last: what each faction sees once everything has moved, been built or destroyed.
    systems_.push_back(std::make_unique<::world::FogSystem>(registry_, fog_));
    // The first frame is already centred on the player.
    if (const auto* position = registry_.get<::world::Position>(player_)) {
        camera_.center = position->point;
    }
}

core::EntityId WorldModel::player_shooter() const {
    const auto* seat = registry_.get<::world::Passenger>(player_);
    return seat != nullptr ? seat->vehicle : player_;
}

game::SaveGame WorldModel::save_game() const {
    game::SaveGame save = save_;
    save.entities = serializer_.snapshot(registry_);
    for (game::EntityRecord& record : ::world::fog_records(fog_)) {
        save.entities.push_back(std::move(record));
    }
    return save;
}

void WorldModel::update(float delta_time) {
    // Paused time is not banked: resuming does not run the ticks it would have made.
    if (paused_) {
        return;
    }
    // Age the traces first, so a shot fired in this update is still drawn.
    for (ShotTrace& trace : shot_traces_) {
        trace.age += delta_time;
    }
    std::erase_if(shot_traces_,
                  [](const ShotTrace& trace) { return trace.age >= ShotTraceDuration; });
    const int ticks = clock_.advance(delta_time * time_scale_);
    for (int tick = 0; tick < ticks; ++tick) {
        run_tick();
    }
    if (transfer_target_ != 0 && !::world::within_transfer_reach(registry_, player_, transfer_target_)) {
        close_transfer();
    }
}

void WorldModel::run_tick() {
    // Requests published by a handler (a request made from a subscriber) wait a tick.
    auto requests = std::move(pending_);
    pending_.clear();
    god_mode_requested_.reset();
    for (const auto& publish : requests) {
        publish(bus_);
    }
    for (const auto& system : systems_) {
        system->update(SimulationTick);
    }
}

void WorldModel::zoom_camera(float steps) {
    // While a transfer or the player menu is open the wheel scrolls its panel instead; the
    // dev tools panel and the map are modal.
    if (paused_ || transfer_target() != 0 || player_menu_open_ || dev_tools_open_ ||
        map_open_) {
        return;
    }
    camera_.zoom_by(steps);
}

void WorldModel::toggle_pause() {
    // The hand that held the mouse button is no longer building.
    work_on(std::nullopt);
    paused_ = !paused_;
}

void WorldModel::toggle_player_menu() {
    if (paused_) {
        return;
    }
    work_on(std::nullopt);
    player_menu_open_ = !player_menu_open_;
}

void WorldModel::toggle_build_bar() {
    if (paused_) {
        return;
    }
    build_bar_open_ = !build_bar_open_;
}

void WorldModel::request_build(::world::BuildingType type, ::world::TileCoord tile) {
    enqueue(::world::BuildRequested{type, tile, player_});
}

::world::FactionId WorldModel::faction() const {
    return ::world::owner_of(registry_, player_);
}

::world::BuildResult WorldModel::build_status(const ::world::Construction& construction) const {
    return ::world::check_unlocked(registry_, construction, faction());
}

::world::BuildResult WorldModel::placement_status(const ::world::Construction& construction,
                                                  ::world::TileCoord tile) const {
    return ::world::can_build(registry_, construction, tile, terrain_, faction(),
                              registry_.get<::world::SolidInventory>(player_));
}

void WorldModel::work_on(std::optional<::world::TileCoord> tile) {
    ::world::Builder* builder = registry_.get<::world::Builder>(player_);
    if (builder == nullptr) {
        return;
    }
    builder->site = 0;
    if (!tile) {
        return;
    }
    const core::EntityId building = ::world::building_at(registry_, *tile);
    if (registry_.has<::world::ConstructionSite>(building)) {
        builder->site = building;
    }
}

void WorldModel::open_transfer(::world::TileCoord tile) {
    core::EntityId building = ::world::building_at(registry_, tile);
    // A vehicle opens like a building: the player loads it (ammo) the same way. Tanks only
    // (a liquid storage, an oil pump, a liquid truck) open too, to show what they hold.
    if (building == 0) {
        building = ::world::vehicle_at(registry_, tile);
    }
    if (building == 0 || registry_.has<::world::ConstructionSite>(building) ||
        (!registry_.has<::world::SolidInventory>(building) &&
         !registry_.has<::world::LiquidInventory>(building)) ||
        !::world::same_faction(registry_, player_, building) ||
        !::world::within_transfer_reach(registry_, player_, building)) {
        return;
    }
    transfer_target_ = building;
}

void WorldModel::request_transfer(core::EntityId from, core::EntityId to, ::world::Item item,
                                  int count) {
    enqueue(::world::ItemTransferRequested{from, to, item, count});
}

void WorldModel::request_workers(core::EntityId building, int count) {
    enqueue(::world::WorkerAssignmentRequested{building, count});
}

void WorldModel::request_recruit(core::EntityId building) {
    enqueue(::world::SoldierRecruitRequested{building});
}

void WorldModel::request_vehicle_resupply(core::EntityId vehicle) {
    enqueue(::world::VehicleResupplyRequested{vehicle});
}

void WorldModel::request_production_method(core::EntityId building, std::size_t method) {
    enqueue(::world::ProductionMethodRequested{building, method});
}

void WorldModel::request_haulers(::world::RouteKey route, ::world::HaulMode mode, int count) {
    enqueue(::world::HaulersRequested{route, mode, count});
}

void WorldModel::request_haul_mode(::world::RouteKey route, ::world::HaulMode mode) {
    enqueue(::world::HaulModeRequested{route, mode});
}

void WorldModel::request_route_trucks(::world::RouteKey route, ::world::HaulMode mode, int delta) {
    enqueue(::world::TruckHaulersRequested{route, mode, delta});
}

void WorldModel::select_units(const ::world::IsoProjection& projection, ::world::ScreenPoint a,
                              ::world::ScreenPoint b) {
    clear_selection();
    for (const core::EntityId id : ::world::soldiers_in(registry_, projection, a, b, faction())) {
        registry_.add(id, ::world::Selected{});
    }
}

void WorldModel::clear_selection() {
    for (const core::EntityId id : selected_units()) {
        registry_.remove<::world::Selected>(id);
    }
}

std::vector<core::EntityId> WorldModel::selected_units() const {
    std::vector<core::EntityId> selected;
    for (const core::Entity& entity : registry_.entities()) {
        if (registry_.has<::world::Selected>(entity.id)) {
            selected.push_back(entity.id);
        }
    }
    return selected;
}

void WorldModel::order_move(::world::TileCoord goal) {
    std::vector<core::EntityId> units = selected_units();
    if (units.empty()) {
        return;
    }
    enqueue(::world::UnitsMoveRequested{std::move(units), goal});
}

void WorldModel::toggle_vehicle() {
    if (registry_.has<::world::Passenger>(player_)) {
        enqueue(::world::VehicleExitRequested{player_});
        return;
    }
    const auto* at = registry_.get<::world::Position>(player_);
    if (at == nullptr) {
        return;
    }
    const core::EntityId nearest = ::world::nearest_vehicle(registry_, at->point, ::world::BoardReach, faction());
    if (nearest == 0) {
        return;
    }
    enqueue(::world::VehicleBoardRequested{player_, nearest});
}

std::vector<core::EntityId> WorldModel::unloadable_vehicles() const {
    const auto* seat = registry_.get<::world::Passenger>(player_);
    std::vector<core::EntityId> vehicles;
    for (const core::Entity& entity : registry_.entities()) {
        const auto* vehicle = registry_.get<::world::Vehicle>(entity.id);
        const bool commanded = registry_.has<::world::Selected>(entity.id) ||
                               (seat != nullptr && seat->vehicle == entity.id);
        if (vehicle == nullptr || !commanded) {
            continue;
        }
        const bool has_units =
            std::any_of(vehicle->passengers.begin(), vehicle->passengers.end(),
                        [this](core::EntityId id) { return id != player_; });
        if (has_units) {
            vehicles.push_back(entity.id);
        }
    }
    return vehicles;
}

void WorldModel::unload_vehicles() {
    for (const core::EntityId vehicle : unloadable_vehicles()) {
        enqueue(::world::VehicleUnloadRequested{vehicle});
    }
}

void WorldModel::shoot_at(::world::TileCoord tile) {
    const core::EntityId shooter = player_shooter();
    const core::EntityId target = ::world::shootable_at(registry_, tile, shooter);
    if (target == 0) {
        return;
    }
    enqueue(::world::ShotRequested{shooter, target});
}

std::optional<::world::WorldPoint> WorldModel::aim_direction() const {
    const auto* position = registry_.get<::world::Position>(player_shooter());
    if (!aim_ || position == nullptr) {
        return std::nullopt;
    }
    return ::world::WorldPoint{aim_->x - position->point.x, aim_->y - position->point.y};
}

std::vector<::world::Pellet> WorldModel::aim_preview() const {
    const core::EntityId shooter = player_shooter();
    const auto direction = aim_direction();
    const auto weapon = ::world::aimed_weapon_of(registry_, shooter);
    if (!direction || !weapon) {
        return {};
    }
    return ::world::trace_pellets(registry_, shooter, *direction, *weapon);
}

std::optional<::world::BlastPreview> WorldModel::blast_preview() const {
    if (!aim_ || !registry_.has<::world::Passenger>(player_)) {
        return std::nullopt;
    }
    return ::world::blast_preview(registry_, player_shooter(), *aim_);
}

void WorldModel::fire_aimed() {
    const core::EntityId shooter = player_shooter();
    const auto direction = aim_direction();
    if (!direction) {
        return;
    }
    if (::world::aimed_weapon_of(registry_, shooter)) {
        enqueue(::world::AimedShotRequested{shooter, *direction});
        return;
    }
    // A lobbing vehicle weapon (the artillery) fires at what is on the aimed tile.
    shoot_at(::world::tile_containing(*aim_));
}

void WorldModel::equip(::world::PlayerWeapon weapon) {
    enqueue(::world::WeaponEquipRequested{player_, weapon});
}

::world::PlayerWeapon WorldModel::equipped_weapon() const {
    const auto* loadout = registry_.get<::world::Loadout>(player_);
    return loadout != nullptr ? loadout->equipped : ::world::Loadout{}.equipped;
}

void WorldModel::dodge() {
    if (registry_.has<::world::Passenger>(player_)) {
        return;
    }
    const auto* mover = registry_.get<::world::Mover>(player_);
    if (mover != nullptr && ::world::length(mover->direction) > 0.0f) {
        enqueue(::world::DodgeRequested{player_, mover->direction});
        return;
    }
    if (const auto direction = aim_direction(); direction && ::world::length(*direction) > 0.0f) {
        enqueue(::world::DodgeRequested{player_, *direction});
        return;
    }
    const auto* facing = registry_.get<::world::Facing>(player_);
    const float degrees = facing != nullptr ? facing->degrees : ::world::Facing{}.degrees;
    enqueue(::world::DodgeRequested{player_, ::world::direction_of(degrees)});
}

void WorldModel::order_units(::world::TileCoord tile) {
    const std::vector<core::EntityId> units = selected_units();
    // Onto a vehicle: the other selected units get in (the vehicle itself, if selected,
    // stays where it is).
    const core::EntityId vehicle = ::world::vehicle_at(registry_, tile);
    if (vehicle != 0 && ::world::same_faction(registry_, player_, vehicle)) {
        std::vector<core::EntityId> boarding;
        std::copy_if(units.begin(), units.end(), std::back_inserter(boarding),
                     [vehicle](core::EntityId id) { return id != vehicle; });
        if (!boarding.empty()) {
            enqueue(::world::UnitsBoardRequested{std::move(boarding), vehicle});
            return;
        }
    }
    const core::EntityId supply = ::world::building_at(registry_, tile);
    if (supply != 0 && registry_.has<::world::Supply>(supply) &&
        ::world::same_faction(registry_, player_, supply)) {
        enqueue(::world::UnitsResupplyRequested{units, supply});
        return;
    }
    const core::EntityId target = ::world::shootable_at(registry_, tile, player_);
    if (target == 0 || std::find(units.begin(), units.end(), target) != units.end()) {
        order_move(tile);
        return;
    }
    enqueue(::world::UnitsAttackRequested{units, target});
}

void WorldModel::toggle_dev_tools() {
    if (paused_) {
        return;
    }
    dev_tools_open_ = !dev_tools_open_;
}

void WorldModel::toggle_map() {
    if (paused_) {
        return;
    }
    map_open_ = !map_open_;
}

void WorldModel::set_time_scale(float scale) {
    if (scale <= 0.0f) {
        return;
    }
    time_scale_ = scale;
}

void WorldModel::dev_add_items(::world::ItemType item, int count) {
    enqueue(::world::DevItemsRequested{player_, item, count});
}

void WorldModel::dev_spawn(const std::string& archetype, const std::string& label, bool enemy,
                           bool crewed) {
    const ::world::FactionId side =
        enemy ? ::world::rival_faction(registry_, faction()) : faction();
    enqueue(::world::DevSpawnRequested{archetype, label, side, player_shooter(), crewed});
}

void WorldModel::dev_heal() { enqueue(::world::DevHealRequested{player_}); }

void WorldModel::set_god_mode(bool enabled) {
    enqueue(::world::DevGodModeRequested{player_, enabled});
    god_mode_requested_ = enabled;
}

bool WorldModel::god_mode() const {
    if (god_mode_requested_) {
        return *god_mode_requested_;
    }
    return registry_.has<::world::Invulnerable>(player_);
}

void WorldModel::dev_finish_construction() {
    enqueue(::world::DevFinishConstructionRequested{faction()});
}

std::vector<::world::AiTraits> WorldModel::ai_traits() const {
    return ::world::ai_traits(registry_);
}

void WorldModel::dev_ai_personality(::world::FactionId faction, float aggressiveness,
                                    float conservativeness) {
    enqueue(::world::DevAiPersonalityRequested{faction, aggressiveness, conservativeness});
}

void WorldModel::cancel() {
    if (transfer_target_ != 0) {
        close_transfer();
        return;
    }
    if (player_menu_open_) {
        close_player_menu();
        return;
    }
    if (map_open_) {
        map_open_ = false;
        return;
    }
    if (dev_tools_open_) {
        close_dev_tools();
        return;
    }
    toggle_pause();
}

} // namespace scene::world
