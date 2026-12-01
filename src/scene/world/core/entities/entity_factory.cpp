#include "scene/world/core/entities/entity_factory.hpp"

#include "scene/world/core/components/persistent.hpp"
#include "scene/world/core/entities/ai_commander.hpp"
#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/building.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/character.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"
#include "scene/world/core/entities/soldier.hpp"
#include "scene/world/core/entities/worker.hpp"

namespace world {

void EntityFactory::register_archetype(std::string archetype, Spawner spawner) {
    spawners_.insert_or_assign(std::move(archetype), std::move(spawner));
}

std::optional<core::EntityId> EntityFactory::spawn(core::Registry& registry,
                                                   const std::string& archetype,
                                                   const std::string& label) const {
    const auto found = spawners_.find(archetype);
    if (found == spawners_.end()) {
        return std::nullopt;
    }
    const core::EntityId id = found->second(registry, label);
    registry.add(id, Persistent{archetype});
    return id;
}

EntityFactory make_entity_factory() {
    EntityFactory factory;
    factory.register_archetype("character", [](core::Registry& registry, const std::string& label) {
        return spawn_character(registry, label, WorldPoint{0.0f, 0.0f});
    });
    factory.register_archetype(BuildingArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_building(registry, label);
    });
    factory.register_archetype(WorkerArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_worker(registry, label, WorldPoint{0.0f, 0.0f});
    });
    factory.register_archetype(SoldierArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_soldier(registry, label, WorldPoint{0.0f, 0.0f});
    });
    factory.register_archetype(BattleTankArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_battle_tank(registry, label, WorldPoint{0.0f, 0.0f});
    });
    factory.register_archetype(CargoTruckArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_cargo_truck(registry, label, WorldPoint{0.0f, 0.0f});
    });
    factory.register_archetype(LiquidCargoTruckArchetype,
                               [](core::Registry& registry, const std::string& label) {
                                   return spawn_liquid_cargo_truck(registry, label, WorldPoint{0.0f, 0.0f});
                               });
    factory.register_archetype(MobileArtilleryArchetype,
                               [](core::Registry& registry, const std::string& label) {
                                   return spawn_mobile_artillery(registry, label, WorldPoint{0.0f, 0.0f});
                               });
    factory.register_archetype(AiCommanderArchetype, [](core::Registry& registry, const std::string& label) {
        return spawn_ai_commander(registry, label);
    });
    return factory;
}

} // namespace world
