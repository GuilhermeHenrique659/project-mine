#pragma once

namespace world {

// The two guns the player character carries (no item needed): Q equips the shotgun, E the
// handgun. They are aimed (see trace_pellets) and fire the player's Ammo.
enum class PlayerWeapon { Shotgun, Handgun };

// What an aimed weapon does: each shot spends one Ammo and fires `pellets` straight lines
// up to `range` tiles, spread evenly over a cone `spread_degrees` wide around the aim (one
// pellet = a straight shot). Every pellet deals `damage` to what it hits; `cooldown` is the
// seconds before the next shot.
struct AimedWeaponStats {
    float range;
    int damage;
    float cooldown;
    int pellets;
    float spread_degrees;
};

// The numbers of each player weapon (docs/gameplay.md).
constexpr AimedWeaponStats aimed_weapon_stats(PlayerWeapon weapon) {
    switch (weapon) {
        case PlayerWeapon::Shotgun: return {4.0f, 15, 1.0f, 7, 40.0f};
        case PlayerWeapon::Handgun: break;
    }
    return {8.0f, 25, 0.4f, 1, 0.0f};
}

// The player weapon an entity has in hand and the seconds left before it can fire again
// (see AimedFireSystem). Not saved: a loaded player holds the handgun.
struct Loadout {
    PlayerWeapon equipped = PlayerWeapon::Handgun;
    float cooldown = 0.0f;
};

} // namespace world
