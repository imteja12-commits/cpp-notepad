#pragma once

#include "core/Types.hpp"
#include "graphics/Renderer.hpp"

#include <SDL.h>
#include <cstdint>
#include <unordered_map>

namespace notepad {

enum class IconId : uint32_t {
    Plus = 0,
    Save,
    MoreVertical,
    NotesList,
    Undo,
    Redo,
    SelectAll,
    Copy,
    Cut,
    Paste,
    Moon,
    Sun,
    Trash,
    Close,
    Check,
    KeyboardHide,
    Activity
};

// Procedural 24x24 vector icons rasterized once into anti-aliased cached white alpha textures,
// tinted at draw time via SDL_SetTextureColorMod (zero emojis, zero external image assets!).
class IconRenderer {
public:
    IconRenderer() = default;
    ~IconRenderer();

    IconRenderer(const IconRenderer&) = delete;
    IconRenderer& operator=(const IconRenderer&) = delete;

    void clearCache() noexcept;
    void drawIcon(Renderer& renderer, IconId icon, const RectF& bounds, Color tint);

private:
    struct CacheKey {
        IconId id;
        int sizePx;

        bool operator==(const CacheKey& other) const noexcept {
            return id == other.id && sizePx == other.sizePx;
        }
    };

    struct CacheKeyHash {
        size_t operator()(const CacheKey& k) const noexcept {
            return (static_cast<size_t>(k.id) << 16) ^ static_cast<size_t>(k.sizePx);
        }
    };

    SDL_Texture* getOrCreate(Renderer& renderer, IconId icon, int sizePx);
    static SDL_Surface* rasterize(IconId icon, int sizePx);

    std::unordered_map<CacheKey, SDL_Texture*, CacheKeyHash> cache_;
};

} // namespace notepad
