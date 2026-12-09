#include "scene/world/core/construction/construction.hpp"

#include "scene/world/core/entities/battle_tank.hpp"
#include "scene/world/core/entities/cargo_truck.hpp"
#include "scene/world/core/entities/liquid_cargo_truck.hpp"
#include "scene/world/core/entities/mobile_artillery.hpp"

#include "scene/world/core/construction/construction_builder.hpp"

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/components/worker.hpp"

namespace world {

std::string_view building_type_key(BuildingType type) {
    switch (type) {
        case BuildingType::Mine: return "Mine";
        case BuildingType::Storage: return "Storage";
        case BuildingType::Steelworks: return "Steelworks";
        case BuildingType::ElectronicFactory: return "ElectronicFactory";
        case BuildingType::House: return "House";
        case BuildingType::CoalGenerator: return "CoalGenerator";
        case BuildingType::ToolFactory: return "ToolFactory";
        case BuildingType::AmmoFactory: return "AmmoFactory";
        case BuildingType::WeaponFactory: return "WeaponFactory";
        case BuildingType::Barracks: return "Barracks";
        case BuildingType::TrainingTarget: return "TrainingTarget";
        case BuildingType::OilPump: return "OilPump";
        case BuildingType::LiquidStorage: return "LiquidStorage";
        case BuildingType::Pipe: return "Pipe";
        case BuildingType::EngineFactory: return "EngineFactory";
        case BuildingType::VehicleFactory: return "VehicleFactory";
        case BuildingType::Refinery: return "Refinery";
        case BuildingType::StorageOutpost: return "StorageOutpost";
        case BuildingType::AugmentationFacility: return "AugmentationFacility";
        case BuildingType::Headquarters: break;
    }
    return "Headquarters";
}

std::optional<BuildingType> parse_building_type(std::string_view key) {
    if (key == building_type_key(BuildingType::Headquarters)) {
        return BuildingType::Headquarters;
    }
    if (key == building_type_key(BuildingType::Mine)) {
        return BuildingType::Mine;
    }
    if (key == building_type_key(BuildingType::Storage)) {
        return BuildingType::Storage;
    }
    if (key == building_type_key(BuildingType::Steelworks)) {
        return BuildingType::Steelworks;
    }
    if (key == building_type_key(BuildingType::ElectronicFactory)) {
        return BuildingType::ElectronicFactory;
    }
    if (key == building_type_key(BuildingType::House)) {
        return BuildingType::House;
    }
    if (key == building_type_key(BuildingType::CoalGenerator)) {
        return BuildingType::CoalGenerator;
    }
    if (key == building_type_key(BuildingType::ToolFactory)) {
        return BuildingType::ToolFactory;
    }
    if (key == building_type_key(BuildingType::AmmoFactory)) {
        return BuildingType::AmmoFactory;
    }
    if (key == building_type_key(BuildingType::WeaponFactory)) {
        return BuildingType::WeaponFactory;
    }
    if (key == building_type_key(BuildingType::Barracks)) {
        return BuildingType::Barracks;
    }
    if (key == building_type_key(BuildingType::TrainingTarget)) {
        return BuildingType::TrainingTarget;
    }
    if (key == building_type_key(BuildingType::OilPump)) {
        return BuildingType::OilPump;
    }
    if (key == building_type_key(BuildingType::LiquidStorage)) {
        return BuildingType::LiquidStorage;
    }
    if (key == building_type_key(BuildingType::Pipe)) {
        return BuildingType::Pipe;
    }
    if (key == building_type_key(BuildingType::EngineFactory)) {
        return BuildingType::EngineFactory;
    }
    // "TankFactory": its key in saves written before it became the Vehicle Factory.
    if (key == building_type_key(BuildingType::VehicleFactory) || key == "TankFactory") {
        return BuildingType::VehicleFactory;
    }
    if (key == building_type_key(BuildingType::Refinery)) {
        return BuildingType::Refinery;
    }
    if (key == building_type_key(BuildingType::StorageOutpost)) {
        return BuildingType::StorageOutpost;
    }
    if (key == building_type_key(BuildingType::AugmentationFacility)) {
        return BuildingType::AugmentationFacility;
    }
    return std::nullopt;
}

const std::vector<ConstructionGroup>& construction_catalog() {
    static const std::vector<ConstructionGroup> catalog{
        {ConstructionCategory::Special, "Special", "icon_tab_special",
         {
             ConstructionBuilder{"Headquarters", "icon_headquarters"}
                 .type(BuildingType::Headquarters).size(14, 14).claims(50)
                 .unique()
                 .health(1500)
                 .solar(1000.0f)
                 .build(),
             ConstructionBuilder{"Storage", "icon_storage"}
                 .type(BuildingType::Storage).size(5, 5).health(600)
                 .cost(items::IronOre, 200).effort(600.0f).needs_headquarters()
                 .storage(120)
                 .power(20.0f)
                 .build(),
             ConstructionBuilder{"Liquid Storage", "icon_liquid_storage"}
                 .type(BuildingType::LiquidStorage).size(5, 5).health(600)
                 .cost(items::IronOre, 200).effort(600.0f).needs_headquarters()
                 .tank(12000)
                 .power(20.0f)
                 .build(),
             ConstructionBuilder{"Pipe", "icon_pipe"}
                 .type(BuildingType::Pipe).size(1, 1).claims(0)
                 .cost(items::Steel, 10).effort(100.0f).needs_headquarters()
                 .build(),
             ConstructionBuilder{"House", "icon_house"}
                 .type(BuildingType::House).size(5, 5).health(600)
                 .cost(items::Steel, 100).effort(300.0f).needs_headquarters()
                 .houses(50)
                 .power(20.0f)
                 .build(),
             ConstructionBuilder{"Coal Generator", "icon_coal_generator"}
                 .type(BuildingType::CoalGenerator).size(10, 10).health(1350)
                 .cost(items::Steel, 200).cost(items::CopperOre, 100).effort(1200.0f)
                 .needs_headquarters()
                 .burns(items::Coal, 1.0f, 1000.0f)
                 .build(),
         }},
        {ConstructionCategory::Mine, "Mines", "icon_tab_mines",
         {
             ConstructionBuilder{"Mine", "icon_mine"}
                 .type(BuildingType::Mine).size(6, 6).claims(5).health(600)
                 .cost(items::IronOre, 100).effort(300.0f).needs_headquarters().needs_ore()
                 .mines_ore().crafts_per_second(4.0f)
                 .storage(10).workers(10).power(100.0f)
                 .build(),
             ConstructionBuilder{"Oil Pump", "icon_oil_pump"}
                 .type(BuildingType::OilPump).size(4, 4).claims(5).health(600)
                 .cost(items::Steel, 100).cost(items::IronOre, 100).effort(300.0f)
                 .needs_headquarters().needs_ore(ItemCategory::Liquid)
                 .mines_ore().crafts_per_second(10.0f)
                 .tank(1000).power(100.0f)
                 .build(),
         }},
        {ConstructionCategory::Factory, "Factories", "icon_tab_factories",
         {
             ConstructionBuilder{"Steelworks", "icon_steelworks"}
                 .type(BuildingType::Steelworks).size(12, 12).claims(10).health(1350)
                 .cost(items::IronOre, 300).effort(1200.0f).needs_headquarters()
                 .consumes(items::IronOre, 2).consumes(items::Coal, 2)
                 .produces(items::Steel).crafts_per_second(2.0f)
                 .storage(10).workers(50).power(200.0f)
                 .build(),
             ConstructionBuilder{"Electronic Factory", "icon_electronic_factory"}
                 .type(BuildingType::ElectronicFactory).size(10, 10).claims(10).health(1350)
                 .cost(items::Steel, 200).effort(1200.0f).needs_headquarters()
                 .consumes(items::CopperOre, 2).consumes(items::IronOre, 2)
                 .produces(items::Electronics).crafts_per_second(2.0f)
                 .storage(10).workers(50).power(200.0f)
                 .build(),
             ConstructionBuilder{"Tool Factory", "icon_tool_factory"}
                 .type(BuildingType::ToolFactory).size(10, 10).claims(10).health(1350)
                 .cost(items::Steel, 200).cost(items::Electronics, 100).effort(1200.0f)
                 .needs_headquarters()
                 .consumes(items::Electronics, 1).consumes(items::Steel, 1)
                 .produces(items::Tool).crafts_per_second(2.0f)
                 .storage(10).workers(50).power(300.0f)
                 .build(),
             ConstructionBuilder{"Ammo Factory", "icon_ammo_factory"}
                 .type(BuildingType::AmmoFactory).size(10, 10).claims(10).health(1350)
                 .cost(items::Steel, 200).cost(items::Tool, 100).effort(1200.0f)
                 .needs_headquarters()
                 .consumes(items::Coal, 1).consumes(items::IronOre, 1)
                 .consumes(items::CopperOre, 1)
                 .produces(items::Ammo, 2).crafts_per_second(2.0f)
                 .storage(10).workers(50).power(300.0f)
                 .build(),
             ConstructionBuilder{"Weapon Factory", "icon_weapon_factory"}
                 .type(BuildingType::WeaponFactory).size(10, 10).claims(10).health(1350)
                 .cost(items::Steel, 200).cost(items::Tool, 100).effort(1200.0f)
                 .needs_headquarters()
                 .consumes(items::Steel, 1).consumes(items::Tool, 1)
                 .produces(items::Weapon).crafts_per_second(2.0f)
                 .storage(10).workers(50).power(300.0f)
                 .build(),
             ConstructionBuilder{"Engine Factory", "icon_engine_factory"}
                 .type(BuildingType::EngineFactory).size(10, 10).claims(10).health(1350)
                 .cost(items::Steel, 200).cost(items::Tool, 100).cost(items::Electronics, 50)
                 .effort(1200.0f).needs_headquarters()
                 .consumes(items::Steel, 1).consumes(items::Tool, 1)
                 .produces(items::Engine).crafts_per_second(1.0f / 60.0f)
                 .storage(10).workers(50).power(300.0f)
                 .build(),
             ConstructionBuilder{"Refinery", "icon_refinery"}
                 .type(BuildingType::Refinery).size(12, 12).claims(10).health(1350)
                 .cost(items::Steel, 300).cost(items::Tool, 100).effort(1600.0f)
                 .needs_headquarters()
                 .consumes(items::Oil, 10)
                 .produces(items::Plastic).produces(items::Fuel, 5).produces(items::Sulfur)
                 .crafts_per_second(1.0f)
                 .storage(10).workers(100).power(500.0f)
                 .build(),
             ConstructionBuilder{"Smelter", "icon_smelter"}.build(),
             ConstructionBuilder{"Assembler", "icon_assembler"}.build(),
         }},
        {ConstructionCategory::Military, "Military", "icon_tab_military",
         {
             ConstructionBuilder{"Barracks", "icon_barracks"}
                 .type(BuildingType::Barracks).size(10, 10).health(1350)
                 .cost(items::Steel, 200).cost(items::Tool, 100).effort(1200.0f)
                 .needs_headquarters()
                 .recruits().supplies()
                 .power(200.0f)
                 .build(),
             ConstructionBuilder{"Storage Outpost", "icon_storage_outpost"}
                 .type(BuildingType::StorageOutpost).size(5, 5).claims(10).health(600)
                 .cost(items::IronOre, 100).effort(200.0f).needs_headquarters()
                 .supplies(20)
                 .stores(items::Fuel, 50)
                 .build(),
             ConstructionBuilder{"Augmentation Facility", "icon_augmentation_facility"}
                 .type(BuildingType::AugmentationFacility).size(8, 8)
                 .cost(items::Steel, 200).cost(items::Electronics, 100).cost(items::Tool, 50)
                 .effort(1200.0f).needs_headquarters()
                 .augments()
                 .storage(0)
                 .stores(items::Steel, 2).stores(items::Electronics, 2).stores(items::Tool, 2)
                 .stores(items::Weapon, 5).stores(items::Ammo, 2)
                 .power(300.0f)
                 .build(),
             ConstructionBuilder{"Vehicle Factory", "icon_vehicle_factory"}
                 .type(BuildingType::VehicleFactory).size(12, 12).claims(10).health(1350)
                 .cost(items::Steel, 300).cost(items::Tool, 100).cost(items::Electronics, 100)
                 .effort(1200.0f).needs_headquarters()
                 .consumes(items::Engine, 12).consumes(items::Weapon, 5)
                 .consumes(items::Steel, 200).consumes(items::Electronics, 200)
                 .consumes(items::Tool, 100)
                 .spawns(BattleTankArchetype, "Battle Tank").crafts_per_second(1.0f / 120.0f)
                 .method("Battle Tank")
                 .consumes(items::Engine, 4).consumes(items::Steel, 80)
                 .consumes(items::Electronics, 30).consumes(items::Tool, 30)
                 .spawns(CargoTruckArchetype, "Cargo Truck").crafts_per_second(1.0f / 60.0f)
                 .method("Cargo Truck")
                 .consumes(items::Engine, 4).consumes(items::Steel, 100)
                 .consumes(items::Electronics, 30).consumes(items::Tool, 30)
                 .spawns(LiquidCargoTruckArchetype, "Liquid Cargo Truck")
                 .crafts_per_second(1.0f / 60.0f)
                 .method("Liquid Cargo Truck")
                 .consumes(items::Engine, 6).consumes(items::Weapon, 4)
                 .consumes(items::Steel, 150).consumes(items::Electronics, 120)
                 .consumes(items::Tool, 60)
                 .spawns(MobileArtilleryArchetype, "Mobile Artillery")
                 .crafts_per_second(1.0f / 90.0f)
                 .method("Mobile Artillery")
                 .storage(0).workers(50).power(400.0f)
                 .build(),
             ConstructionBuilder{"Training Target", "icon_training_target"}
                 .type(BuildingType::TrainingTarget).size(1, 1).claims(0)
                 .needs_headquarters()
                 .training_target()
                 .build(),
             ConstructionBuilder{"Turret", "icon_turret"}.build(),
             ConstructionBuilder{"Wall", "icon_wall"}.build(),
         }},
    };
    return catalog;
}

const Construction* find_construction(BuildingType type) {
    for (const auto& group : construction_catalog()) {
        for (const auto& construction : group.constructions) {
            if (construction.type == type) {
                return &construction;
            }
        }
    }
    return nullptr;
}

} // namespace world
