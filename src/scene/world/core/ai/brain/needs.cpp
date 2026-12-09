#include "scene/world/core/ai/brain/needs.hpp"

#include <algorithm>
#include <array>
#include <span>

#include "scene/world/core/ai/ai_tuning.hpp"

namespace world {

namespace {

// The chain that arms soldiers and then builds vehicles, and the one that makes fuel, in the
// order their links are built.
constexpr std::array ArmsChain{BuildingType::Steelworks,     BuildingType::ElectronicFactory,
                               BuildingType::ToolFactory,    BuildingType::WeaponFactory,
                               BuildingType::AmmoFactory,    BuildingType::Barracks,
                               BuildingType::EngineFactory,  BuildingType::VehicleFactory,
                               BuildingType::AugmentationFacility};
constexpr std::array FuelChain{BuildingType::OilPump, BuildingType::Refinery};

struct OreMine {
    TileType ore;
    Item item;
};
constexpr std::array OreMines{OreMine{TileType::IronOre, items::IronOre}, OreMine{TileType::Coal, items::Coal},
                              OreMine{TileType::CopperOre, items::CopperOre}};

struct Intermediate {
    Item item;
    BuildingType factory;
};
constexpr std::array Intermediates{Intermediate{items::Steel, BuildingType::Steelworks},
                                   Intermediate{items::Electronics, BuildingType::ElectronicFactory},
                                   Intermediate{items::Tool, BuildingType::ToolFactory}};

// How the personality scales each need around the neutral weight of 1.
float personality_weight(AiNeed need, const AiPersonality& personality) {
    switch (need) {
        case AiNeed::Military:
        case AiNeed::Supply: return AiNeutralTrait + personality.aggressiveness;
        case AiNeed::Power:
        case AiNeed::Housing:
        case AiNeed::Storage: return AiNeutralTrait + personality.conservativeness;
        case AiNeed::Input:
        case AiNeed::ChainLink: break;
    }
    return 1.0f;
}

// Collects the needs of one faction, scaled by its personality.
class NeedCollector {
public:
    NeedCollector(const AiWorld& world, FactionId faction, const AiPersonality& personality)
        : world_(world), faction_(faction), personality_(personality) {}

    void add(AiNeed need, BuildingType type, float weight, std::optional<TileType> ore = std::nullopt) {
        if (!world_.is_buildable(type)) {
            return;
        }
        needs_.push_back({need, type, ore, weight * personality_weight(need, personality_)});
    }

    // The first of `chain` the faction has none of (among the buildable ones).
    void add_first_missing(std::span<const BuildingType> chain) {
        for (const BuildingType type : chain) {
            if (!world_.is_buildable(type)) {
                continue;
            }
            if (world_.built_count(faction_, type, std::nullopt) == 0) {
                add(AiNeed::ChainLink, type, AiChainLinkWeight);
                return;
            }
        }
    }

    std::vector<AiNeedScore> sorted() {
        needs_.erase(std::remove_if(needs_.begin(), needs_.end(), [](const AiNeedScore& n) { return n.score <= 0.0f; }),
                     needs_.end());
        std::stable_sort(needs_.begin(), needs_.end(),
                         [](const AiNeedScore& a, const AiNeedScore& b) { return a.score > b.score; });
        return std::move(needs_);
    }

private:
    const AiWorld& world_;
    FactionId faction_;
    const AiPersonality& personality_;
    std::vector<AiNeedScore> needs_;
};

} // namespace

std::optional<AiBuildStep> ai_producer_of(Item item) {
    for (const OreMine& mine : OreMines) {
        if (mine.item == item) {
            return AiBuildStep{BuildingType::Mine, mine.ore};
        }
    }
    for (const Intermediate& made : Intermediates) {
        if (made.item == item) {
            return AiBuildStep{made.factory, std::nullopt};
        }
    }
    return std::nullopt;
}

std::vector<AiNeedScore> ai_needs(const AiWorld& world, FactionId faction, const AiPersonality& personality,
                                  const AiPriorities& priorities) {
    NeedCollector collector(world, faction, personality);

    const AiWorkforce force = world.workforce(faction);
    if (force.jobs > force.workers) {
        collector.add(AiNeed::Housing, BuildingType::House, AiHousingWeight);
    }
    if (world.power_deficit(faction)) {
        collector.add(AiNeed::Power, BuildingType::CoalGenerator, AiPowerDeficitWeight);
    } else if (world.power_short(faction, BuildingType::WeaponFactory, priorities.power_margin)) {
        collector.add(AiNeed::Power, BuildingType::CoalGenerator, AiPowerWeight);
    }
    for (const OreMine& mine : OreMines) {
        if (world.stock_of(faction, mine.item) < AiLowStock) {
            collector.add(AiNeed::Input, BuildingType::Mine, AiInputWeight, mine.ore);
        }
    }
    // A low intermediate asks for more of its factory only once one stands: before that the
    // factory is a link of the chain.
    for (const Intermediate& made : Intermediates) {
        if (world.stock_of(faction, made.item) < AiLowStock && world.built_count(faction, made.factory, std::nullopt) > 0) {
            collector.add(AiNeed::Input, made.factory, AiInputWeight);
        }
    }
    // Soldiers dry while the ammo stock runs low: the one Ammo Factory is not enough.
    if (world.soldier_count(faction).dry > 0 && world.stock_of(faction, items::Ammo) < AiLowStock &&
        world.built_count(faction, BuildingType::AmmoFactory, std::nullopt) > 0) {
        collector.add(AiNeed::Input, BuildingType::AmmoFactory, AiInputWeight);
    }
    collector.add_first_missing(ArmsChain);
    collector.add_first_missing(FuelChain);

    // The army is capped by its barracks: at the cap, with the means to arm more, another barracks.
    const int barracks = world.built_count(faction, BuildingType::Barracks, std::nullopt);
    const bool can_arm = world.stock_of(faction, items::Weapon) > 0 && world.stock_of(faction, items::Ammo) > 0;
    if (barracks > 0 && can_arm && world.soldier_count(faction).total >= priorities.army_per_barracks * barracks) {
        collector.add(AiNeed::Military, BuildingType::Barracks, AiMilitaryWeight);
    }

    // An army with no supply point near the front (or none at all): an outpost.
    const core::EntityId target = world.attack_target(faction, 0);
    const bool has_army = world.soldier_count(faction).total > 0;
    const std::optional<TileCoord> front = target == 0 || !has_army ? std::nullopt : world.building_tile(target);
    if (front) {
        const std::optional<int> reach = world.supply_distance(faction, *front);
        if (!reach || *reach > AiOutpostDistance) {
            collector.add(AiNeed::Supply, BuildingType::StorageOutpost, AiSupplyWeight);
        }
    }

    const std::optional<float> fill = world.storage_fill(faction);
    if (fill && *fill >= AiStorageFullShare) {
        collector.add(AiNeed::Storage, BuildingType::Storage, AiStorageWeight);
    }
    return collector.sorted();
}

} // namespace world
