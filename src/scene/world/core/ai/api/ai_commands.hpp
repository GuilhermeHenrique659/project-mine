#pragma once

#include <variant>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/hauler.hpp"
#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/isometric.hpp"
#include "scene/world/core/pathfinding/route_network.hpp"

namespace world {

// What an AI can ask for. Each is one of the requests the player's screen sends (the event
// named beside it); the systems apply the rules.

// Gives a workplace `count` idle workers, or calls back -count of them (WorkerAssignmentRequested).
struct AssignWorkers {
    core::EntityId workplace = 0;
    int count = 0;
};

// Makes `count` idle workers haulers of a route in `mode`, or sends -count back (HaulersRequested).
struct RequestHaulers {
    RouteKey route;
    HaulMode mode = HaulMode::Take;
    int count = 0;
};

// Places a building of `type` on `tile`, paid from `payer` (BuildRequested).
struct Build {
    BuildingType type = BuildingType::Headquarters;
    TileCoord tile{};
    core::EntityId payer = 0;
};

// Trains one soldier at a barracks (SoldierRecruitRequested).
struct Recruit {
    core::EntityId barracks = 0;
};

// Orders units to attack a building (UnitsAttackRequested).
struct Attack {
    std::vector<core::EntityId> units;
    core::EntityId target = 0;
};

// Orders units to walk to a tile (UnitsMoveRequested).
struct Move {
    std::vector<core::EntityId> units;
    TileCoord tile{};
};

// Sends units to an Augmentation Facility for their next augment (UnitsAugmentRequested).
struct AugmentUnits {
    std::vector<core::EntityId> units;
    core::EntityId facility = 0;
};

using AiCommand = std::variant<AssignWorkers, RequestHaulers, Build, Recruit, Attack, Move, AugmentUnits>;

} // namespace world
