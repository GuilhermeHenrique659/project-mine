#include "scene/world/core/systems/haul_system.hpp"

#include <algorithm>
#include <vector>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/route_follower.hpp"
#include "scene/world/core/components/worker.hpp"
#include "scene/world/core/events/worker_events.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/core/hauling.hpp"
#include "scene/world/core/occupancy.hpp"

namespace world {

HaulSystem::HaulSystem(core::Registry& registry, event::EventBus& bus, const RouteNetwork& network)
    : registry_(registry),
      network_(network),
      haulers_subscription_(event::subscribe_scoped<HaulersRequested>(
          bus,
          [this](const HaulersRequested& request) {
              if (request.count > 0) {
                  assign(request.route, request.mode, request.count);
              } else {
                  release(request.route, -request.count);
              }
          })),
      mode_subscription_(event::subscribe_scoped<HaulModeRequested>(
          bus, [this](const HaulModeRequested& request) {
              registry_.each<Hauler>([&](core::EntityId, Hauler& hauler) {
                  if (hauler.route == request.route) {
                      hauler.mode = request.mode;
                  }
              });
          })) {}

void HaulSystem::assign(RouteKey route, HaulMode mode, int count) {
    const Route* found = network_.find(route);
    const core::EntityId headquarters = find_headquarters(registry_, owner_of(registry_, route.from));
    // Workers cannot carry liquids: only solid routes take haulers.
    if (found == nullptr || found->kind != RouteKind::Logistic ||
        found->cargo != RouteCargo::Solid || headquarters == 0) {
        return;
    }
    std::vector<core::EntityId> hired;
    registry_.each<Worker>([&](core::EntityId id, Worker& worker) {
        if (static_cast<int>(hired.size()) >= count || worker.state != WorkerState::Idle ||
            !same_faction(registry_, id, route.from)) {
            return;
        }
        worker.state = WorkerState::Working;
        worker.workplace = 0;
        hired.push_back(id);
    });
    for (const core::EntityId id : hired) {
        registry_.add(id, Hauler{route, mode});
        // First to the storage along the headquarters' route (joined where it stands).
        follow(registry_, id, RouteFollower{RouteKey{headquarters, route.from}});
    }
}

void HaulSystem::release(RouteKey route, int count) {
    std::vector<core::EntityId> released;
    registry_.each<Hauler>([&](core::EntityId id, Hauler& hauler) {
        if (static_cast<int>(released.size()) < count && hauler.route == route) {
            released.push_back(id);
        }
    });
    for (const core::EntityId id : released) {
        send_home(id);
    }
}

void HaulSystem::send_home(core::EntityId worker) {
    const Hauler* hauler = registry_.get<Hauler>(worker);
    if (hauler == nullptr) {
        return;
    }
    const core::EntityId storage = hauler->route.from;
    registry_.remove<Hauler>(worker);
    send_worker_home(registry_, worker, storage);
}

void HaulSystem::resolve_loaded() {
    std::vector<core::EntityId> loaded;
    registry_.each<PendingHaulerLinks>(
        [&](core::EntityId id, PendingHaulerLinks&) { loaded.push_back(id); });
    for (const core::EntityId id : loaded) {
        const PendingHaulerLinks links = *registry_.get<PendingHaulerLinks>(id);
        registry_.remove<PendingHaulerLinks>(id);
        const core::EntityId headquarters = find_headquarters(registry_, owner_of(registry_, id));
        const RouteKey route{building_at(registry_, links.from), building_at(registry_, links.to)};
        const Route* found = network_.find(route);
        Worker* worker = registry_.get<Worker>(id);
        if (worker == nullptr) {
            continue;
        }
        if (found == nullptr || found->kind != RouteKind::Logistic || headquarters == 0) {
            worker->state = WorkerState::Idle;
            worker->workplace = 0;
            continue;
        }
        worker->state = WorkerState::Working;
        registry_.add(id, Hauler{route, links.mode, links.joined});
        if (links.joined) {
            RouteFollower loop{route, RouteEnd::Loop};
            loop.forward = links.forward;
            follow(registry_, id, loop);
            continue;
        }
        follow(registry_, id, RouteFollower{RouteKey{headquarters, route.from}});
    }
}

void HaulSystem::update(float) {
    resolve_loaded();
    std::vector<core::EntityId> haulers;
    registry_.each<Hauler>([&](core::EntityId id, Hauler&) { haulers.push_back(id); });
    for (const core::EntityId id : haulers) {
        Hauler& hauler = *registry_.get<Hauler>(id);
        const Route* route = network_.find(hauler.route);
        if (route == nullptr || !registry_.has<Building>(hauler.route.from) ||
            !registry_.has<Building>(hauler.route.to)) {
            send_home(id);
            continue;
        }
        const Position* position = registry_.get<Position>(id);
        SolidInventory* carried = registry_.get<SolidInventory>(id);
        if (!route->reachable() || position == nullptr || carried == nullptr) {
            continue;
        }
        const TileCoord tile = tile_containing(position->point);
        if (!hauler.joined) {
            if (tile == route->tiles.front()) {
                hauler.joined = true;
                follow(registry_, id, RouteFollower{hauler.route, RouteEnd::Loop});
            }
            continue;
        }
        const bool at_storage = tile == route->tiles.front();
        const bool at_producer = tile == route->tiles.back();
        if (!at_storage && !at_producer) {
            continue;
        }
        SolidInventory* here =
            registry_.get<SolidInventory>(at_storage ? hauler.route.from : hauler.route.to);
        const SolidInventory* there =
            registry_.get<SolidInventory>(at_storage ? hauler.route.to : hauler.route.from);
        if (here == nullptr || there == nullptr) {
            continue;
        }
        // Drop what this end receives, then pick up what it sends: at the producer, inputs
        // in (Put) then output out (Take); at the storage, output in (Take) then inputs out
        // (Put). With Both, every trip carries one way and the other.
        const bool receives = at_producer ? puts(hauler.mode) : takes(hauler.mode);
        const bool sends = at_producer ? takes(hauler.mode) : puts(hauler.mode);
        if (receives) {
            unload(*carried, *here);
        }
        if (sends) {
            load(*carried, *here, *there);
        }
    }
}

} // namespace world
