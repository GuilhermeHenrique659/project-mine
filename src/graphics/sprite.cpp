#include "graphics/sprite.hpp"

#include "graphics/texture_manager.hpp"

namespace graphics {

namespace {

// Draws `source` of `texture` over `dest`; nothing for a null texture. Returns whether it drew.
bool draw_region(ui::Canvas& canvas, const Texture* texture, std::optional<ui::Rect> source,
                 ui::Rect dest, ui::TextureDraw options) {
    if (texture == nullptr) {
        return false;
    }
    options.source = source;
    canvas.draw_texture(*texture, dest, options);
    return true;
}

} // namespace

bool draw_sprite(ui::Canvas& canvas, const Sprite& sprite, ui::Rect dest,
                 ui::TextureDraw options) {
    if (draw_loaded_sprite(canvas, sprite, dest, options)) {
        return true;
    }
    // The region belongs to the missing texture: the fallback is drawn whole.
    return draw_region(canvas, TextureManager::instance().fallback(), std::nullopt, dest, options);
}

bool draw_loaded_sprite(ui::Canvas& canvas, const Sprite& sprite, ui::Rect dest,
                        ui::TextureDraw options) {
    return draw_region(canvas, TextureManager::instance().find(sprite.texture), sprite.source,
                       dest, options);
}

bool draw_frame(ui::Canvas& canvas, const SpriteFrame& frame, ui::Rect dest,
                ui::TextureDraw options) {
    return draw_region(canvas, TextureManager::instance().find(frame.texture), frame.source, dest,
                       options);
}

} // namespace graphics
