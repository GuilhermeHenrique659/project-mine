#pragma once

#include <optional>

namespace world {

// Kinds of item that can be stored in an inventory.
enum class ItemType { IronOre, CopperOre, Coal, Steel, Electronics, Tool, Ammo, Weapon, Oil, Diesel, Engine, Gas, Plastic, Sulfur };

// The last ItemType: a loop over every item type goes up to it. Move it when appending one.
inline constexpr ItemType LastItemType = ItemType::Sulfur;

// Physical state of an item: decides which inventories can store it (SolidInventory or
// LiquidInventory).
enum class ItemCategory { Solid, Liquid };

// An item definition: its type and how many fit in one inventory slot.
struct Item {
    ItemType type;
    int max_stack;
    ItemCategory category = ItemCategory::Solid;

    bool operator==(const Item&) const = default;
};

// The item definitions, one place to tune them.
namespace items {
inline constexpr Item IronOre{ItemType::IronOre, 100};
inline constexpr Item CopperOre{ItemType::CopperOre, 100};
inline constexpr Item Coal{ItemType::Coal, 100};
inline constexpr Item Steel{ItemType::Steel, 100};
inline constexpr Item Electronics{ItemType::Electronics, 100};
inline constexpr Item Tool{ItemType::Tool, 100};
inline constexpr Item Ammo{ItemType::Ammo, 100};
inline constexpr Item Weapon{ItemType::Weapon, 1};
inline constexpr Item Engine{ItemType::Engine, 100};
inline constexpr Item Oil{ItemType::Oil, 100, ItemCategory::Liquid};
inline constexpr Item Diesel{ItemType::Diesel, 100, ItemCategory::Liquid};
inline constexpr Item Gas{ItemType::Gas, 100, ItemCategory::Liquid};
inline constexpr Item Plastic{ItemType::Plastic, 100};
inline constexpr Item Sulfur{ItemType::Sulfur, 100};
} // namespace items

// The definition of an item type.
constexpr Item item_of(ItemType type) {
    switch (type) {
        case ItemType::CopperOre: return items::CopperOre;
        case ItemType::Coal: return items::Coal;
        case ItemType::Steel: return items::Steel;
        case ItemType::Electronics: return items::Electronics;
        case ItemType::Tool: return items::Tool;
        case ItemType::Ammo: return items::Ammo;
        case ItemType::Weapon: return items::Weapon;
        case ItemType::Oil: return items::Oil;
        case ItemType::Diesel: return items::Diesel;
        case ItemType::Engine: return items::Engine;
        case ItemType::Gas: return items::Gas;
        case ItemType::Plastic: return items::Plastic;
        case ItemType::Sulfur: return items::Sulfur;
        case ItemType::IronOre: break;
    }
    return items::IronOre;
}

// How the player fires a weapon: Automatic keeps firing while the button is held,
// SemiAutomatic fires once per click.
enum class FireMode { SemiAutomatic, Automatic };

// What a weapon item does when fired: `range` in tiles, `damage` in hit points,
// `cooldown` in seconds between shots, its fire mode and `accuracy`, the chance (0 to 1) a
// shot by a shooter without experience hits (see hit_chance). A gun lobbing shells
// (artillery) also has a `min_range` (tiles) it cannot fire within, a `blast_radius`
// (tiles) around the target its hit damages everything in, and `fires_stationary`: it
// fires only while its vehicle stands still.
struct WeaponStats {
    float range;
    int damage;
    float cooldown;
    FireMode mode;
    float accuracy;
    float min_range = 0.0f;
    float blast_radius = 0.0f;
    bool fires_stationary = false;
};

// The stats of an item type that can be fired; empty for anything that is not a weapon.
constexpr std::optional<WeaponStats> weapon_stats(ItemType type) {
    if (type == ItemType::Weapon) {
        return WeaponStats{6.0f, 25, 1.0f, FireMode::SemiAutomatic, 0.6f};
    }
    return std::nullopt;
}

// A quantity of one item, as held in a single inventory slot.
struct ItemStack {
    Item item;
    int count;
};

// Name of an item type for the player to read ("Iron Ore", "Coal").
constexpr const char* to_string(ItemType type) {
    switch (type) {
        case ItemType::CopperOre: return "Copper Ore";
        case ItemType::Coal: return "Coal";
        case ItemType::Steel: return "Steel";
        case ItemType::Electronics: return "Electronics";
        case ItemType::Tool: return "Tool";
        case ItemType::Ammo: return "Ammo";
        case ItemType::Weapon: return "Weapon";
        case ItemType::Oil: return "Oil";
        case ItemType::Diesel: return "Diesel";
        case ItemType::Engine: return "Engine";
        case ItemType::Gas: return "Gas";
        case ItemType::Plastic: return "Plastic";
        case ItemType::Sulfur: return "Sulfur";
        case ItemType::IronOre: break;
    }
    return "Iron Ore";
}

} // namespace world
