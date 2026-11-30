#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "core/registry.hpp"
#include "scene/world/core/components/drive.hpp"

// A vehicle drive strategy that records what the systems ask of it and moves the way the
// test sets: `velocity` and `forward` as given, control_towards() answers `towards`.
struct FakeDrive : world::VehicleDrive {
    world::WorldPoint moving{};
    world::WorldPoint facing{1.0f, 0.0f};
    world::DriveControl towards{0.5f, -0.5f};

    std::vector<world::DriveControl> steps;
    mutable std::optional<world::WorldPoint> asked_towards;
    int blocked = 0;

    void step(world::DriveControl control, float) override { steps.push_back(control); }
    world::WorldPoint velocity() const override { return moving; }
    world::WorldPoint forward() const override { return facing; }
    world::DriveControl control_towards(world::WorldPoint direction) const override {
        asked_towards = direction;
        return towards;
    }
    void on_blocked() override { ++blocked; }
};

// Gives `id` a Drive with a FakeDrive and returns the fake (owned by the registry).
inline FakeDrive& add_fake_drive(core::Registry& registry, core::EntityId id) {
    auto fake = std::make_unique<FakeDrive>();
    FakeDrive& observed = *fake;
    registry.add(id, world::Drive{std::move(fake)});
    return observed;
}
