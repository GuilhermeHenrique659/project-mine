#include <gtest/gtest.h>

#include <set>
#include <string>

#include "scene/world/core/components/liquid_inventory.hpp"
#include "scene/world/core/components/solid_inventory.hpp"
#include "scene/world/core/components/military.hpp"
#include "scene/world/core/components/power.hpp"
#include "scene/world/core/construction/construction.hpp"

TEST(ConstructionCatalog, HasSpecialMinesFactoriesAndMilitaryInThatOrder) {
    // Given / When
    const auto& catalog = world::construction_catalog();

    // Then
    ASSERT_EQ(catalog.size(), 4u);
    EXPECT_EQ(catalog[0].category, world::ConstructionCategory::Special);
    EXPECT_EQ(catalog[1].category, world::ConstructionCategory::Mine);
    EXPECT_EQ(catalog[2].category, world::ConstructionCategory::Factory);
    EXPECT_EQ(catalog[3].category, world::ConstructionCategory::Military);
}

TEST(ConstructionCatalog, EveryCategoryOffersConstructionsWithTheirOwnIcons) {
    // Given
    const auto& catalog = world::construction_catalog();
    std::set<std::string> icons;
    std::size_t total = 0;

    // When
    for (const auto& group : catalog) {
        EXPECT_FALSE(group.constructions.empty()) << group.name;
        icons.insert(group.icon);
        ++total;
        for (const auto& construction : group.constructions) {
            icons.insert(construction.icon);
            ++total;
        }
    }

    // Then
    EXPECT_EQ(icons.size(), total);
}

TEST(BuildingType, EveryTypeRoundTripsThroughItsOwnSaveKey) {
    // Given
    const int last = static_cast<int>(world::LastBuildingType);
    std::set<std::string_view> keys;

    for (int i = 0; i <= last; ++i) {
        const auto type = static_cast<world::BuildingType>(i);

        // When
        const std::string_view key = world::building_type_key(type);

        // Then
        EXPECT_FALSE(key.empty()) << i;
        EXPECT_EQ(world::parse_building_type(key), type) << key;
        keys.insert(key);
    }
    EXPECT_EQ(keys.size(), static_cast<std::size_t>(last + 1));
}

TEST(BuildingType, AnUnknownSaveKeyParsesToNothing) {
    // Given / When
    const auto parsed = world::parse_building_type("Spaceport");

    // Then
    EXPECT_FALSE(parsed.has_value());
}

TEST(BuildingType, ASaveFromBeforeTheRenameLoadsTheTankFactoryAsTheVehicleFactory) {
    // Given / When
    const auto parsed = world::parse_building_type("TankFactory");

    // Then
    EXPECT_EQ(parsed, world::BuildingType::VehicleFactory);
}

TEST(ConstructionCatalog, SteelworksHasGeneralSlotsAndOneSectionForIronOreAndOneForCoal) {
    // Given
    world::SolidInventory inventory =
        *world::find_construction(world::BuildingType::Steelworks)->blueprint.find<world::SolidInventory>();

    // When
    const int iron_left = inventory.add(world::items::IronOre, 1000);
    const int coal_left = inventory.add(world::items::Coal, 1000);
    const int steel_left = inventory.add(world::items::Steel, 2000);

    // Then: 5 slots each for iron and coal, 10 general slots for the steel
    EXPECT_EQ(inventory.capacity(), 20u);
    EXPECT_EQ(iron_left, 500);
    EXPECT_EQ(coal_left, 500);
    EXPECT_EQ(steel_left, 1000);
}

TEST(ConstructionCatalog, CoalGeneratorStoresOnlyCoalInFiveSlots) {
    // Given
    world::SolidInventory inventory = *world::find_construction(world::BuildingType::CoalGenerator)
                                      ->blueprint.find<world::SolidInventory>();

    // When
    const int coal_left = inventory.add(world::items::Coal, 1000);
    const int iron_left = inventory.add(world::items::IronOre, 10);

    // Then
    EXPECT_EQ(inventory.capacity(), 5u);
    EXPECT_EQ(coal_left, 500);
    EXPECT_EQ(iron_left, 10);
}

TEST(ConstructionCatalog, ElectronicFactoryHasGeneralSlotsAndOneSectionForCopperOreAndOneForIronOre) {
    // Given
    const world::Construction* factory =
        world::find_construction(world::BuildingType::ElectronicFactory);
    ASSERT_NE(factory, nullptr);
    world::SolidInventory inventory = *factory->blueprint.find<world::SolidInventory>();

    // When
    const int copper_left = inventory.add(world::items::CopperOre, 1000);
    const int iron_left = inventory.add(world::items::IronOre, 1000);
    const int electronics_left = inventory.add(world::items::Electronics, 2000);

    // Then: 5 slots each for copper and iron, 10 general slots for the electronics
    EXPECT_EQ(inventory.capacity(), 20u);
    EXPECT_EQ(copper_left, 500);
    EXPECT_EQ(iron_left, 500);
    EXPECT_EQ(electronics_left, 1000);
}

TEST(ConstructionCatalog, AmmoFactoryHasGeneralSlotsAndOneSectionPerInput) {
    // Given
    const world::Construction* factory = world::find_construction(world::BuildingType::AmmoFactory);
    ASSERT_NE(factory, nullptr);
    world::SolidInventory inventory = *factory->blueprint.find<world::SolidInventory>();

    // When
    const int coal_left = inventory.add(world::items::Coal, 1000);
    const int iron_left = inventory.add(world::items::IronOre, 1000);
    const int copper_left = inventory.add(world::items::CopperOre, 1000);
    const int ammo_left = inventory.add(world::items::Ammo, 2000);

    // Then: 5 slots per input, 10 general slots for the ammo
    EXPECT_EQ(inventory.capacity(), 25u);
    EXPECT_EQ(coal_left, 500);
    EXPECT_EQ(iron_left, 500);
    EXPECT_EQ(copper_left, 500);
    EXPECT_EQ(ammo_left, 1000);
}

TEST(ConstructionCatalog, ToolAndWeaponFactoriesKeepTheirInputsOutOfTheGeneralSlots) {
    // Given
    const world::Construction* tool_factory =
        world::find_construction(world::BuildingType::ToolFactory);
    const world::Construction* weapon_factory =
        world::find_construction(world::BuildingType::WeaponFactory);
    ASSERT_NE(tool_factory, nullptr);
    ASSERT_NE(weapon_factory, nullptr);
    world::SolidInventory tools = *tool_factory->blueprint.find<world::SolidInventory>();
    world::SolidInventory weapons = *weapon_factory->blueprint.find<world::SolidInventory>();

    // When
    const int electronics_left = tools.add(world::items::Electronics, 1000);
    const int tool_steel_left = tools.add(world::items::Steel, 1000);
    const int tool_left = tools.add(world::items::Tool, 2000);
    const int weapon_steel_left = weapons.add(world::items::Steel, 1000);
    const int weapon_tool_left = weapons.add(world::items::Tool, 1000);
    const int weapon_left = weapons.add(world::items::Weapon, 2000);

    // Then: 5 slots per input, 10 general slots for the output
    EXPECT_EQ(electronics_left, 500);
    EXPECT_EQ(tool_steel_left, 500);
    EXPECT_EQ(tool_left, 1000);
    EXPECT_EQ(weapon_steel_left, 500);
    EXPECT_EQ(weapon_tool_left, 500);
    EXPECT_EQ(weapon_left, 1990);
}

TEST(ConstructionCatalog, BarracksIsASupplyHolding5WeaponsAnd5AmmoStacksOnly) {
    // Given
    const world::Construction* barracks = world::find_construction(world::BuildingType::Barracks);
    ASSERT_NE(barracks, nullptr);
    ASSERT_NE(barracks->blueprint.find<world::SolidInventory>(), nullptr);
    world::SolidInventory inventory = *barracks->blueprint.find<world::SolidInventory>();

    // When
    const int weapons_left = inventory.add(world::items::Weapon, 600);
    const int ammo_left = inventory.add(world::items::Ammo, 600);
    const int steel_left = inventory.add(world::items::Steel, 10);

    // Then
    EXPECT_NE(barracks->blueprint.find<world::Supply>(), nullptr);
    EXPECT_EQ(weapons_left, 595);
    EXPECT_EQ(ammo_left, 100);
    EXPECT_EQ(steel_left, 10);
}

TEST(ConstructionCatalog, LiquidStorageTakesLiquidsAndRefusesSolids) {
    // Given
    world::LiquidInventory tank = *world::find_construction(world::BuildingType::LiquidStorage)
                                       ->blueprint.find<world::LiquidInventory>();

    // When
    const int solid_left = tank.add(world::items::IronOre, 50);
    const int oil_left = tank.add(world::items::Oil, 500);

    // Then
    EXPECT_EQ(solid_left, 50);
    EXPECT_EQ(oil_left, 0);
    EXPECT_EQ(tank.count(world::items::Oil), 500);
}

TEST(ConstructionCatalog, EngineFactoryKeepsItsInputsOutOfTheGeneralSlots) {
    // Given
    const world::Construction* factory =
        world::find_construction(world::BuildingType::EngineFactory);
    ASSERT_NE(factory, nullptr);
    world::SolidInventory inventory = *factory->blueprint.find<world::SolidInventory>();

    // When
    const int steel_left = inventory.add(world::items::Steel, 1000);
    const int tool_left = inventory.add(world::items::Tool, 1000);
    const int engine_left = inventory.add(world::items::Engine, 2000);

    // Then: 5 slots per input, 10 general slots for the engines
    EXPECT_EQ(steel_left, 500);
    EXPECT_EQ(tool_left, 500);
    EXPECT_EQ(engine_left, 1000);
}

TEST(ConstructionCatalog, VehicleFactoryHoldsOnlyItsPartsWithRoomForFiveWeapons) {
    // Given
    const world::Construction* factory = world::find_construction(world::BuildingType::VehicleFactory);
    ASSERT_NE(factory, nullptr);
    world::SolidInventory inventory = *factory->blueprint.find<world::SolidInventory>();

    // When
    const int weapons_left = inventory.add(world::items::Weapon, 6);
    const int engines_left = inventory.add(world::items::Engine, 1000);
    const int ammo_left = inventory.add(world::items::Ammo, 10);

    // Then: 5 filtered slots per part and no general slot
    EXPECT_EQ(weapons_left, 1);
    EXPECT_EQ(engines_left, 500);
    EXPECT_EQ(ammo_left, 10);
}

TEST(ConstructionCatalog, RefineryHasAnOilTankAFuelTankAndGeneralSlotsForPlasticAndSulfur) {
    // Given
    const world::Construction* refinery = world::find_construction(world::BuildingType::Refinery);
    ASSERT_NE(refinery, nullptr);
    world::LiquidInventory tanks = *refinery->blueprint.find<world::LiquidInventory>();
    world::SolidInventory slots = *refinery->blueprint.find<world::SolidInventory>();

    // When
    const int oil_left = tanks.add(world::items::Oil, 1000);
    const int gas_left = tanks.add(world::items::Fuel, 1000);
    const int fuel_left = tanks.add(world::items::Fuel, 10);
    const int plastic_left = slots.add(world::items::Plastic, 600);
    const int sulfur_left = slots.add(world::items::Sulfur, 600);

    // Then: 500 units per tank, nothing for another liquid, 10 general slots for the solids
    EXPECT_EQ(oil_left, 500);
    EXPECT_EQ(gas_left, 500);
    EXPECT_EQ(fuel_left, 10);
    EXPECT_EQ(plastic_left, 0);
    EXPECT_EQ(sulfur_left, 200);
}

TEST(ConstructionCatalog, StorageOutpostIsAnUnpoweredSupplyHoldingOnlyWeaponsAmmoAndFuel) {
    // Given
    const world::Construction* outpost = world::find_construction(world::BuildingType::StorageOutpost);
    ASSERT_NE(outpost, nullptr);
    ASSERT_NE(outpost->blueprint.find<world::SolidInventory>(), nullptr);
    ASSERT_NE(outpost->blueprint.find<world::LiquidInventory>(), nullptr);
    world::SolidInventory stock = *outpost->blueprint.find<world::SolidInventory>();
    world::LiquidInventory tank = *outpost->blueprint.find<world::LiquidInventory>();

    // When
    const int weapons_left = stock.add(world::items::Weapon, 100);
    const int ammo_left = stock.add(world::items::Ammo, 3000);
    const int steel_left = stock.add(world::items::Steel, 10);
    const int fuel_left = tank.add(world::items::Fuel, 6000);
    const int oil_left = tank.add(world::items::Oil, 10);

    // Then
    EXPECT_NE(outpost->blueprint.find<world::Supply>(), nullptr);
    EXPECT_EQ(outpost->blueprint.find<world::PowerConsumer>(), nullptr);
    EXPECT_EQ(weapons_left, 80);
    EXPECT_EQ(ammo_left, 1000);
    EXPECT_EQ(steel_left, 10);
    EXPECT_EQ(fuel_left, 1000);
    EXPECT_EQ(oil_left, 10);
}

TEST(ConstructionCatalog, AugmentationFacilityHoldsOnlyWhatAugmentsCostAndIsNoSupply) {
    // Given
    const world::Construction* facility =
        world::find_construction(world::BuildingType::AugmentationFacility);
    ASSERT_NE(facility, nullptr);
    ASSERT_NE(facility->blueprint.find<world::SolidInventory>(), nullptr);
    world::SolidInventory stock = *facility->blueprint.find<world::SolidInventory>();

    // When
    const int steel_left = stock.add(world::items::Steel, 300);
    const int electronics_left = stock.add(world::items::Electronics, 300);
    const int tools_left = stock.add(world::items::Tool, 300);
    const int weapons_left = stock.add(world::items::Weapon, 10);
    const int ammo_left = stock.add(world::items::Ammo, 300);
    const int ore_left = stock.add(world::items::IronOre, 10);

    // Then: soldiers must not resupply from the augments' stock
    EXPECT_NE(facility->blueprint.find<world::Augmenter>(), nullptr);
    EXPECT_EQ(facility->blueprint.find<world::Supply>(), nullptr);
    EXPECT_EQ(steel_left, 100);
    EXPECT_EQ(electronics_left, 100);
    EXPECT_EQ(tools_left, 100);
    EXPECT_EQ(weapons_left, 5);
    EXPECT_EQ(ammo_left, 100);
    EXPECT_EQ(ore_left, 10);
}
