#pragma once

#include <array>
#include <optional>
#include <string>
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
//                                            clips "idle", "walk", "run"
//   units/battle_tank                        rows split the turn evenly from North,
//                                            clockwise (36 = one per 10 degrees),
//                                            clips "idle" (parked) and "drive" (moving)
//   units/forklift                           a hauling worker; same layout as the tank
//
// Names are resolved once, in the constructor; the lookups below only index arrays.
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

    // None without a battle tank sprite (it keeps its box). Moving or running = "drive".
    // `facing_degrees` is the model's angle (world::Facing: 0 = North, clockwise); the
    // sheet's rows split the turn evenly from North and the nearest row is used.
    std::optional<SpriteFrame> battle_tank(float facing_degrees,
                                           ::world::CharacterState state, float seconds) const;
    // A hauling worker's forklift, rows and clips as the battle tank. None without a sheet.
    std::optional<SpriteFrame> forklift(float facing_degrees,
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
    static constexpr std::size_t TileTypes = static_cast<std::size_t>(::world::TileType::CrudeOil) + 1;
    static constexpr std::size_t CharacterStates =
        static_cast<std::size_t>(::world::CharacterState::Running) + 1;

    SpriteLibrary library_;
    std::array<std::optional<ClipHandle>, BuildingTypes> buildings_;
    std::array<std::optional<ClipHandle>, TileTypes> tiles_;
    std::array<std::optional<ClipHandle>, CharacterStates> character_;
    FacingSheet tank_;
    FacingSheet forklift_;
};

// The sprite names GameSprites looks for: "buildings/electronic_factory", "environment/iron_ore".
std::string building_sprite_name(::world::BuildingType type);
std::string tile_sprite_name(::world::TileType type);
inline constexpr const char* CharacterSpriteName = "units/character";
inline constexpr const char* BattleTankSpriteName = "units/battle_tank";
inline constexpr const char* ForkliftSpriteName = "units/forklift";

} // namespace graphics
