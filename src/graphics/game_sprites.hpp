#pragma once

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/compass.hpp"
#include "graphics/sprite_library.hpp"
#include "scene/world/core/components/character.hpp"
#include "scene/world/core/construction/building_type.hpp"
#include "scene/world/core/terrain/terrain.hpp"

namespace graphics {

// Which sprite the game shows for what, found by naming convention in the library, so a
// new sprite needs no code: drop `<name>.sprite` and its sheet under resource/sprite/.
//
//   buildings/<building key in snake_case>   a finished building, clip "idle",
//                                            anchored on its footprint centre
//   environment/<tile type in snake_case>    a terrain tile, clip "idle"; each row is a
//                                            variant, picked per tile
//   units/character                          one row per Direction (enum order),
//                                            clips "idle", "walk", "run", and
//                                            "dodge" (a roll, played once per dash)
//   units/<vehicle sprite>                   a vehicle (world::Vehicle::sprite:
//                                            battle_tank, cargo_truck...) or the
//                                            hauling worker's forklift: rows split the
//                                            turn evenly from North, clockwise (36 = one
//                                            per 10 degrees), clips "idle" (parked) and
//                                            "drive" (moving)
//
// Names are resolved once, in the constructor (a vehicle sheet the first time it is
// asked for); the lookups below only index arrays.
class GameSprites {
public:
    // No sprite at all: everything keeps its plain shape.
    GameSprites() : GameSprites(SpriteLibrary{}) {}
    explicit GameSprites(SpriteLibrary library);

    // A shared instance with no sprite, for views built without a library.
    static const GameSprites& none();

    // None when the type has no sprite (it keeps its box).
    std::optional<SpriteFrame> building(::world::BuildingType type, float seconds) const;
    // None when the type has no sprite (it keeps its colour).
    std::optional<SpriteFrame> tile(::world::TileType type, ::world::TileCoord tile,
                                    float seconds) const;
    // None without a character sprite (it keeps its box).
    std::optional<SpriteFrame> character(Direction facing,
                                         ::world::CharacterState state, float seconds) const;
    // The dodge roll `progress` of the way through the dash (0 = it starts, 1 = it ends),
    // in the row of the dash direction: the whole clip spans the dash, whatever its rate.
    // None when the character sheet has no "dodge" clip (it keeps its usual frame).
    std::optional<SpriteFrame> dodge(Direction direction, float progress) const;

    // The vehicle sheet `sprite` (vehicle_sprite_name), none without one (it keeps its
    // box). Moving or running = "drive". `facing_degrees` is the model's angle
    // (world::Facing: 0 = North, clockwise); the sheet's rows split the turn evenly from
    // North and the nearest row is used.
    std::optional<SpriteFrame> vehicle(std::string_view sprite, float facing_degrees,
                                       ::world::CharacterState state, float seconds) const;

private:
    // A sheet whose rows split the turn evenly from North: "idle" and "drive" (or idle).
    struct FacingSheet {
        std::optional<ClipHandle> idle;
        std::optional<ClipHandle> drive;
        int rows = 1;
    };
    FacingSheet facing_sheet(const std::string& name) const;
    std::optional<SpriteFrame> facing_frame(const FacingSheet& sheet, float facing_degrees,
                                            ::world::CharacterState state, float seconds) const;

    static constexpr std::size_t BuildingTypes =
        static_cast<std::size_t>(::world::LastBuildingType) + 1;
    static constexpr std::size_t TileTypes = static_cast<std::size_t>(::world::LastTileType) + 1;
    static constexpr std::size_t CharacterStates =
        static_cast<std::size_t>(::world::LastCharacterState) + 1;

    SpriteLibrary library_;
    std::array<std::optional<ClipHandle>, BuildingTypes> buildings_;
    std::array<std::optional<ClipHandle>, TileTypes> tiles_;
    std::array<std::optional<ClipHandle>, CharacterStates> character_;
    std::optional<ClipHandle> dodge_;
    // Vehicle sheets by sprite, resolved the first time each is drawn.
    mutable std::map<std::string, FacingSheet, std::less<>> vehicles_;
};

// The sprite names GameSprites looks for: "buildings/electronic_factory", "environment/iron_ore".
std::string building_sprite_name(::world::BuildingType type);
std::string tile_sprite_name(::world::TileType type);
inline constexpr const char* CharacterSpriteName = "units/character";
// The sheet of a vehicle sprite: "units/battle_tank".
std::string vehicle_sprite_name(std::string_view sprite);
// The hauling worker's forklift (drawn through GameSprites::vehicle).
inline constexpr const char* ForkliftSprite = "forklift";

} // namespace graphics
