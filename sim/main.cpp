#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "logging/logger.hpp"
#include "sim/simulation.hpp"
#include "text/parse.hpp"

namespace {

// Empty when the list is empty or any item is not a number.
std::vector<std::uint64_t> parse_seeds(std::string_view list) {
    std::vector<std::uint64_t> seeds;
    while (!list.empty()) {
        const std::size_t comma = list.find(',');
        const auto seed = text::parse<std::uint64_t>(list.substr(0, comma));
        if (!seed) {
            return {};
        }
        seeds.push_back(*seed);
        list = comma == std::string_view::npos ? std::string_view{} : list.substr(comma + 1);
    }
    return seeds;
}

int usage() {
    std::cerr << "usage: project-mine-sim [--seeds 1,42,2024] [--minutes N]\n";
    return 1;
}

} // namespace

int main(int argc, char** argv) {
    logging::set_sink([](logging::Level, const std::string&) {}); // the game logs go nowhere: only the summary is printed
    std::vector<std::uint64_t> seeds{1, 42, 2024};
    int minutes = 10;
    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) {
            return usage();
        }
        const std::string_view name = argv[i];
        const std::string_view value = argv[i + 1];
        if (name == "--seeds") {
            seeds = parse_seeds(value);
            if (seeds.empty()) {
                return usage();
            }
            continue;
        }
        const auto parsed = name == "--minutes" ? text::parse<int>(value) : std::nullopt;
        if (!parsed || *parsed < 1) {
            return usage();
        }
        minutes = *parsed;
    }
    for (const std::uint64_t seed : seeds) {
        std::cout << sim::format_result(sim::run_simulation(seed, minutes)) << std::flush;
    }
    return 0;
}
