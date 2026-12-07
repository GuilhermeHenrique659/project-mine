#include "scene/world/core/fog/fog_save.hpp"

#include <cstdint>
#include <sstream>
#include <string>

#include "text/parse.hpp"

namespace world {

namespace {
constexpr const char* FactionField = "faction";
// "x,y x,y ...": the chunks the faction has seen.
constexpr const char* ChunksField = "chunks";
} // namespace

std::vector<game::EntityRecord> fog_records(const FogOfWar& fog) {
    std::vector<game::EntityRecord> records;
    for (const FactionId faction : fog.factions()) {
        std::string chunks;
        for (const ChunkCoord chunk : fog.known_chunks(faction)) {
            if (!chunks.empty()) {
                chunks += ' ';
            }
            chunks += text::format(chunk.x) + ',' + text::format(chunk.y);
        }
        game::EntityRecord record{std::string(FogArchetype), "", {}};
        record.fields[FactionField] = text::format(static_cast<std::uint16_t>(faction));
        record.fields[ChunksField] = chunks;
        records.push_back(std::move(record));
    }
    return records;
}

void restore_fog(FogOfWar& fog, const std::vector<game::EntityRecord>& records) {
    for (const game::EntityRecord& record : records) {
        if (record.archetype != FogArchetype) {
            continue;
        }
        const auto faction_field = record.fields.find(FactionField);
        const auto chunks_field = record.fields.find(ChunksField);
        if (faction_field == record.fields.end() || chunks_field == record.fields.end()) {
            continue;
        }
        const auto faction = text::parse<std::uint16_t>(faction_field->second);
        if (!faction) {
            continue;
        }
        std::istringstream chunks(chunks_field->second);
        std::string pair;
        while (chunks >> pair) {
            const auto comma = pair.find(',');
            if (comma == std::string::npos) {
                continue;
            }
            const auto x = text::parse<int>(std::string_view(pair).substr(0, comma));
            const auto y = text::parse<int>(std::string_view(pair).substr(comma + 1));
            if (x && y) {
                fog.mark_explored(FactionId{*faction}, {*x, *y});
            }
        }
    }
}

} // namespace world
