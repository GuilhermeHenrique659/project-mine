#pragma once

#include "scene/world/core/camera.hpp"
#include "scene/world/core/components/owner.hpp"
#include "scene/world/core/fog/fog_of_war.hpp"
#include "scene/world/render/renderer.hpp"

namespace scene::world {

// The fog of war as `viewer` knows the map: drawn above the ground and the territory and
// below the entities. A chunk it has never seen is covered in black; an explored one is
// dimmed and shows the buildings remembered there (their footprint in their faction's
// colour and their name), as they were when last seen; a visible one is left as it is.
// The fog and the camera must outlive the renderer.
class FogRenderer : public Renderer {
public:
    FogRenderer(const ::world::FogOfWar& fog, const ::world::Camera& camera,
                ::world::FactionId viewer)
        : fog_(fog), camera_(camera), viewer_(viewer) {}

    void draw(ui::Canvas& canvas, ui::Size screen) const override;

private:
    const ::world::FogOfWar& fog_;
    const ::world::Camera& camera_;
    ::world::FactionId viewer_;
};

} // namespace scene::world
