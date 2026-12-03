#pragma once

#include "core/registry.hpp"
#include "scene/world/core/camera.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/render/renderer.hpp"

namespace scene::world {

// Draws the territory each faction claims (see territory.hpp): a faint fill on every claimed
// tile on screen and a border along the edges between a claimed tile and a tile its faction
// does not claim, in faction_color(faction, viewer). Drawn above the terrain, below the
// entities. The registry and the camera must outlive the renderer.
class TerritoryRenderer : public Renderer {
public:
    TerritoryRenderer(const core::Registry& registry, const ::world::Camera& camera,
                      ::world::FactionId viewer)
        : registry_(registry), camera_(camera), viewer_(viewer) {}

    void draw(ui::Canvas& canvas, ui::Size screen) const override;

private:
    const core::Registry& registry_;
    const ::world::Camera& camera_;
    ::world::FactionId viewer_;
};

} // namespace scene::world
