// End-to-end checks of the AI at war: whole new games played headless for a long time,
// judged on their war timeline (sim::WarTracker). Slow (minutes), so they live in their
// own executable, project-mine-e2e, which ctest does not run (see docs/testing.md).
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <future>
#include <map>
#include <vector>

#include "logging/logger.hpp"
#include "sim/simulation.hpp"

namespace {

constexpr int GameMinutes = 90;
constexpr int SampleEvery = 5;
const std::vector<std::uint64_t> Seeds{1, 42};

// Every seed's game, played once (in parallel) and shared by all the checks.
const std::map<std::uint64_t, sim::SimResult>& games() {
    static const std::map<std::uint64_t, sim::SimResult> played = [] {
        logging::set_sink([](logging::Level, const std::string&) {});
        std::vector<std::future<sim::SimResult>> runs;
        for (const std::uint64_t seed : Seeds) {
            runs.push_back(std::async(std::launch::async, [seed] { return sim::run_simulation(seed, GameMinutes, SampleEvery); }));
        }
        std::map<std::uint64_t, sim::SimResult> results;
        for (auto& run : runs) {
            sim::SimResult result = run.get();
            results.emplace(result.seed, std::move(result));
        }
        return results;
    }();
    return played;
}

bool is_ai(const sim::WarSnapshot& war) { return war.faction != world::PlayerFaction; }

// The AI factions' war at the last sample taken by `minute` (all of them when none is).
std::vector<sim::WarSnapshot> ai_war_at(const sim::SimResult& game, int minute) {
    std::vector<sim::WarSnapshot> result;
    for (const sim::WarSample& sample : game.war) {
        if (sample.minute > minute) {
            break;
        }
        result.clear();
        std::copy_if(sample.factions.begin(), sample.factions.end(), std::back_inserter(result), is_ai);
    }
    return result;
}

// The most `field` any AI faction reached at any sample of the game.
template <typename Field>
int best_over_game(const sim::SimResult& game, Field field) {
    int best = 0;
    for (const sim::WarSample& sample : game.war) {
        for (const sim::WarSnapshot& war : sample.factions) {
            best = is_ai(war) ? std::max(best, field(war)) : best;
        }
    }
    return best;
}

} // namespace

TEST(AiWar, EveryAiFieldsAnArmedArmyWithinFortyFiveMinutes) {
    for (const auto& [seed, game] : games()) {
        // Given a new game played for 45 minutes
        // When the AI factions' armies are counted (one wiped out by then needs none)
        const auto factions = ai_war_at(game, 45);

        // Then each one still standing has at least 8 armed soldiers
        for (const sim::WarSnapshot& war : factions) {
            if (war.has_headquarters) {
                EXPECT_GE(war.armed, 8) << "seed " << seed << " faction " << static_cast<int>(war.faction);
            }
        }
    }
}

TEST(AiWar, ArmiesGrowPastTheOldCapOfTwelve) {
    for (const auto& [seed, game] : games()) {
        // Given a new game played to the end
        // When the largest AI army of the game is taken
        const int largest = best_over_game(game, [](const sim::WarSnapshot& w) { return w.soldiers; });

        // Then it holds more than 30 soldiers
        EXPECT_GT(largest, 30) << "seed " << seed;
    }
}

TEST(AiWar, AiBuildsVehiclesAndSendsThemToFight) {
    for (const auto& [seed, game] : games()) {
        // Given a new game played to the end
        // When the AI vehicles sent to attack are counted
        const int attacking = best_over_game(game, [](const sim::WarSnapshot& w) { return w.vehicles_attacking; });

        // Then some AI attacked with at least two vehicles at once
        EXPECT_GE(attacking, 2) << "seed " << seed;
    }
}

TEST(AiWar, FrontlineSoldiersStaySupplied) {
    for (const auto& [seed, game] : games()) {
        for (const sim::WarSample& sample : game.war) {
            for (const sim::WarSnapshot& war : sample.factions) {
                // Given an AI army of at least 8 soldiers at some point of the game
                if (!is_ai(war) || war.soldiers < 8) {
                    continue;
                }
                // When its soldiers with a weapon but no ammo are counted
                // Then at most a quarter of the army is dry
                EXPECT_LE(war.out_of_ammo * 4, war.soldiers)
                    << "seed " << seed << " minute " << sample.minute << " faction " << static_cast<int>(war.faction);
            }
        }
    }
}

TEST(AiWar, AnAiDestroysAnEnemyHeadquarters) {
    for (const auto& [seed, game] : games()) {
        // Given a new game played to the end
        // When the AI factions are checked at the last sample
        const auto factions = ai_war_at(game, GameMinutes);

        // Then at least one has lost its headquarters to an enemy
        const bool someone_fell = std::any_of(factions.begin(), factions.end(),
                                              [](const sim::WarSnapshot& w) { return !w.has_headquarters; });
        EXPECT_TRUE(someone_fell) << "seed " << seed;
    }
}
