#include "scene/world/core/ai/threat_map.hpp"

#include <cmath>

#include "scene/world/core/components/combat.hpp"
#include "scene/world/core/components/position.hpp"
#include "scene/world/core/components/vehicle.hpp"
#include "scene/world/core/faction.hpp"

namespace world {

namespace {

int cell_of(float coordinate) {
    return static_cast<int>(std::floor(coordinate / static_cast<float>(ThreatCellSize)));
}

float cell_centre(int cell) {
    return static_cast<float>(cell * ThreatCellSize) + static_cast<float>(ThreatCellSize) / 2.0f;
}

} // namespace

void ThreatMap::rebuild(const core::Registry& registry, const FogOfWar* fog) {
    cells_.clear();
    fog_ = fog;
    for (const core::Entity& entity : registry.entities()) {
        const Position* position = registry.get<Position>(entity.id);
        const Health* health = registry.get<Health>(entity.id);
        // A passenger fights through its vehicle, which counts already; what belongs to nobody
        // is nobody's enemy.
        if (position == nullptr || health == nullptr || !registry.has<Shooter>(entity.id) ||
            registry.has<Passenger>(entity.id) || owner_of(registry, entity.id) == NoFaction) {
            continue;
        }
        const std::pair<int, int> cell{cell_of(position->point.x), cell_of(position->point.y)};
        cells_[cell][owner_of(registry, entity.id)] +=
            static_cast<float>(health->current) / static_cast<float>(MaxHealth);
    }
}

float ThreatMap::danger_for(FactionId faction, TileCoord tile, int radius) const {
    const float x = static_cast<float>(tile.x) + 0.5f;
    const float y = static_cast<float>(tile.y) + 0.5f;
    const int reach = radius / ThreatCellSize + 1;
    const int cx = cell_of(x);
    const int cy = cell_of(y);
    float danger = 0.0f;
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            const auto found = cells_.find({cx + dx, cy + dy});
            if (found == cells_.end() ||
                std::hypot(cell_centre(cx + dx) - x, cell_centre(cy + dy) - y) > static_cast<float>(radius)) {
                continue;
            }
            if (fog_ != nullptr &&
                fog_->visibility(faction, {cx + dx, cy + dy}) != ChunkVisibility::Visible) {
                continue;
            }
            for (const auto& [owner, strength] : found->second) {
                danger += owner != faction ? strength : 0.0f;
            }
        }
    }
    return danger;
}

} // namespace world
