#pragma once

#include <string>

#include "core/registry.hpp"

namespace world {

// Archetype name of an AI commander in the entity factory and in saves.
inline constexpr const char* AiCommanderArchetype = "ai_commander";

// An AI commander (see AiCommander): the marker and an empty treasury of
// CharacterInventorySlots slots. Its faction and starting items are given by whoever founds
// the base (start_ai_bases), and come back from the save.
core::EntityId spawn_ai_commander(core::Registry& registry, std::string label);

} // namespace world
