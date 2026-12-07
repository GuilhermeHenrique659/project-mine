#include "scene/world/render/world_map.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <unordered_set>

#include "scene/world/core/components/building.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/faction.hpp"
#include "scene/world/render/faction_color.hpp"

namespace scene::world {

namespace {

constexpr float ChunkTiles = static_cast<float>(::world::ChunkSize);
// Terrain is sampled every SampleStep tiles: one map cell per SampleStep x SampleStep tiles.
constexpr int SampleStep = 4;
constexpr float Margin = 24.0f;    // free border around the map, in pixels
constexpr float TitleHeight = 32.0f;
constexpr int TitleFontSize = 20;
// The smallest side of a unit or building on the map, in pixels.
constexpr float MinMarkSize = 3.0f;
constexpr float PlayerMarkSize = 7.0f;
// Brightness kept by an explored chunk (a visible one keeps all of it).
constexpr float ExploredShade = 0.5f;

constexpr ui::Color Background{12, 12, 16, 255};
constexpr ui::Color Unknown{0, 0, 0, 255};
constexpr ui::Color TitleColor{230, 230, 230, 255};
constexpr ui::Color PlayerColor{255, 255, 255, 255};

// Indexed by TileType.
constexpr std::array<ui::Color, static_cast<std::size_t>(::world::LastTileType) + 1> TileColors{{
    {70, 125, 55, 255},  // Grass
    {45, 85, 160, 255},  // Water
    {150, 155, 170, 255}, // IronOre
    {180, 110, 60, 255}, // CopperOre
    {40, 40, 40, 255},   // Coal
    {75, 45, 80, 255},   // CrudeOil
}};

ui::Color shaded(ui::Color color, float factor) {
    const auto shade = [factor](unsigned char value) {
        return static_cast<unsigned char>(static_cast<float>(value) * factor);
    };
    return {shade(color.r), shade(color.g), shade(color.b), color.a};
}

// A square mark of at least `min_size` pixels centred on the world rectangle.
ui::Rect mark(const MapLayout& layout, ::world::WorldPoint from, float width, float height,
              float min_size) {
    ui::Rect rect = layout.area(from, width, height);
    const float centre_x = rect.x + rect.width / 2.0f;
    const float centre_y = rect.y + rect.height / 2.0f;
    rect.width = std::max(rect.width, min_size);
    rect.height = std::max(rect.height, min_size);
    rect.x = centre_x - rect.width / 2.0f;
    rect.y = centre_y - rect.height / 2.0f;
    return rect;
}

} // namespace

std::optional<MapLayout> MapLayout::fit(const ::world::FogOfWar& fog, ::world::FactionId viewer,
                                        ui::Size screen) {
    const std::vector<::world::ChunkCoord> known = fog.known_chunks(viewer);
    if (known.empty()) {
        return std::nullopt;
    }
    MapLayout layout;
    layout.first_ = known.front();
    layout.last_ = known.front();
    for (const ::world::ChunkCoord chunk : known) {
        layout.first_ = {std::min(layout.first_.x, chunk.x), std::min(layout.first_.y, chunk.y)};
        layout.last_ = {std::max(layout.last_.x, chunk.x), std::max(layout.last_.y, chunk.y)};
    }
    layout.first_ = {layout.first_.x - 1, layout.first_.y - 1};
    layout.last_ = {layout.last_.x + 1, layout.last_.y + 1};

    const float tiles_wide = static_cast<float>(layout.last_.x - layout.first_.x + 1) * ChunkTiles;
    const float tiles_high = static_cast<float>(layout.last_.y - layout.first_.y + 1) * ChunkTiles;
    const float room_wide = std::max(screen.width - 2.0f * Margin, 1.0f);
    const float room_high = std::max(screen.height - TitleHeight - 2.0f * Margin, 1.0f);
    layout.scale_ = std::min(room_wide / tiles_wide, room_high / tiles_high);
    layout.origin_ = {(screen.width - tiles_wide * layout.scale_) / 2.0f,
                      TitleHeight + Margin + (room_high - tiles_high * layout.scale_) / 2.0f};
    return layout;
}

ui::Point MapLayout::to_screen(::world::WorldPoint point) const {
    return {origin_.x + (point.x - static_cast<float>(first_.x) * ChunkTiles) * scale_,
            origin_.y + (point.y - static_cast<float>(first_.y) * ChunkTiles) * scale_};
}

ui::Rect MapLayout::area(::world::WorldPoint from, float width, float height) const {
    const ui::Point corner = to_screen(from);
    return {corner.x, corner.y, width * scale_, height * scale_};
}

void WorldMap::draw(ui::Canvas& canvas, ui::Size screen) const {
    canvas.fill_rect({0.0f, 0.0f, screen.width, screen.height}, Background);
    const std::string title = "Map (M)";
    const ui::Size text = canvas.measure_text(title, TitleFontSize);
    canvas.draw_text(title, {(screen.width - text.width) / 2.0f, Margin / 2.0f}, TitleFontSize,
                     TitleColor);
    const std::optional<MapLayout> layout = MapLayout::fit(fog_, viewer_, screen);
    if (!layout) {
        return;
    }
    draw_terrain(canvas, *layout);
    draw_buildings(canvas, *layout);
    draw_units(canvas, *layout);
}

void WorldMap::draw_terrain(ui::Canvas& canvas, const MapLayout& layout) const {
    constexpr float Step = static_cast<float>(SampleStep);
    for (int cy = layout.first().y; cy <= layout.last().y; ++cy) {
        for (int cx = layout.first().x; cx <= layout.last().x; ++cx) {
            const ::world::ChunkVisibility visibility = fog_.visibility(viewer_, {cx, cy});
            const ::world::WorldPoint corner{cx * ChunkTiles, cy * ChunkTiles};
            if (visibility == ::world::ChunkVisibility::Unknown) {
                canvas.fill_rect(layout.area(corner, ChunkTiles, ChunkTiles), Unknown);
                continue;
            }
            const float factor =
                visibility == ::world::ChunkVisibility::Explored ? ExploredShade : 1.0f;
            for (int y = 0; y < ::world::ChunkSize; y += SampleStep) {
                for (int x = 0; x < ::world::ChunkSize; x += SampleStep) {
                    const ::world::TileCoord sample{cx * ::world::ChunkSize + x + SampleStep / 2,
                                                    cy * ::world::ChunkSize + y + SampleStep / 2};
                    const auto type = static_cast<std::size_t>(terrain_.tile_at(sample));
                    canvas.fill_rect(layout.area({corner.x + x, corner.y + y}, Step, Step),
                                     shaded(TileColors[type], factor));
                }
            }
        }
    }
}

void WorldMap::draw_buildings(ui::Canvas& canvas, const MapLayout& layout) const {
    // Live buildings on visible chunks.
    for (const core::Entity& entity : registry_.entities()) {
        const auto* building = registry_.get<::world::Building>(entity.id);
        if (building == nullptr || !fog_.sees(registry_, viewer_, entity.id)) {
            continue;
        }
        const ::world::WorldPoint origin{static_cast<float>(building->tile.x),
                                         static_cast<float>(building->tile.y)};
        canvas.fill_rect(mark(layout, origin, building->size.width, building->size.height,
                              MinMarkSize),
                         faction_color(::world::owner_of(registry_, entity.id), viewer_));
    }
    // Remembered buildings on explored chunks; one over several chunks is drawn once.
    std::unordered_set<core::EntityId> drawn;
    for (int cy = layout.first().y; cy <= layout.last().y; ++cy) {
        for (int cx = layout.first().x; cx <= layout.last().x; ++cx) {
            for (const ::world::SeenBuilding& seen : fog_.remembered(viewer_, {cx, cy})) {
                if (!drawn.insert(seen.id).second) {
                    continue;
                }
                const ::world::WorldPoint origin{static_cast<float>(seen.tile.x),
                                                 static_cast<float>(seen.tile.y)};
                canvas.fill_rect(
                    mark(layout, origin, seen.size.width, seen.size.height, MinMarkSize),
                    faction_color(seen.owner, viewer_));
            }
        }
    }
}

void WorldMap::draw_units(ui::Canvas& canvas, const MapLayout& layout) const {
    const core::EntityId player = player_();
    for (const core::Entity& entity : registry_.entities()) {
        if (entity.id == player || registry_.has<::world::Building>(entity.id)) {
            continue;
        }
        const auto* position = registry_.get<::world::Position>(entity.id);
        const ::world::FactionId owner = ::world::owner_of(registry_, entity.id);
        if (position == nullptr || owner == ::world::NoFaction ||
            !fog_.sees(registry_, viewer_, entity.id)) {
            continue;
        }
        const ::world::WorldPoint corner{position->point.x - 0.5f, position->point.y - 0.5f};
        canvas.fill_rect(mark(layout, corner, 1.0f, 1.0f, MinMarkSize),
                         faction_color(owner, viewer_));
    }
    const auto* at = registry_.get<::world::Position>(player);
    if (at == nullptr) {
        return;
    }
    const ::world::WorldPoint corner{at->point.x - 0.5f, at->point.y - 0.5f};
    canvas.fill_rect(mark(layout, corner, 1.0f, 1.0f, PlayerMarkSize), PlayerColor);
}

} // namespace scene::world
