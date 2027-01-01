#pragma once

#include "core/Types.hpp"
#include "graphics/Renderer.hpp"

#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <string_view>
#include <unordered_map>

namespace notepad {

enum class FontRole {
    Body,      // Inter-Regular
    Medium,    // Inter-Medium
    SemiBold   // Inter-SemiBold
};

struct FontMetrics {
    int ascent{0};
    int descent{0};
    int height{0};
    int lineSkip{0};
};

// SDL_ttf text engine with bounded LRU texture cache to eliminate redundant glyph rasterization.
class TextRenderer {
public:
    TextRenderer() = default;
    ~TextRenderer();

    TextRenderer(const TextRenderer&) = delete;
    TextRenderer& operator=(const TextRenderer&) = delete;

    // Loads font files from Android APK assets (via SDL_RWFromFile) or explicit filesystem directory.
    bool init(const std::string& fontDirOverride = "");
    void shutdown() noexcept;

    void clearTextureCache() noexcept;
    void trimTextureCache(size_t keepCount) noexcept;

    FontMetrics metrics(FontRole role, int pixelSize);
    int measureWidth(FontRole role, int pixelSize, std::string_view text);

    // Finds the byte offset in `text` whose visual x position is closest to `targetX`.
    size_t offsetForX(FontRole role, int pixelSize, std::string_view text, float targetX);

    // Draws single-line UTF-8 text anchored at (x, yTop) using cached textures.
    void drawText(Renderer& renderer, FontRole role, int pixelSize,
                  std::string_view text, float x, float yTop, Color color,
                  float maxWidth = -1.0f);

    // Truncates text with "..." to fit within `maxWidth` pixels.
    std::string ellipsize(FontRole role, int pixelSize, std::string_view text, float maxWidth);

    uint64_t cacheHits() const noexcept { return cacheHits_; }
    uint64_t cacheMisses() const noexcept { return cacheMisses_; }
    size_t cacheEntries() const noexcept { return cache_.size(); }

    static constexpr size_t kMaxCacheEntries = 192;

private:
    struct FontKey {
        FontRole role;
        int pixelSize;
        bool operator==(const FontKey& o) const noexcept {
            return role == o.role && pixelSize == o.pixelSize;
        }
    };
    struct FontKeyHash {
        size_t operator()(const FontKey& k) const noexcept {
            return (static_cast<size_t>(k.role) << 16) ^ static_cast<size_t>(k.pixelSize);
        }
    };

    struct TextureKey {
        FontRole role;
        int pixelSize;
        uint32_t rgba;
        std::string text;
        bool operator==(const TextureKey& o) const noexcept {
            return role == o.role && pixelSize == o.pixelSize && rgba == o.rgba && text == o.text;
        }
    };
    struct TextureKeyHash {
        size_t operator()(const TextureKey& k) const noexcept {
            size_t h = std::hash<std::string>{}(k.text);
            h ^= (static_cast<size_t>(k.role) + 0x9e3779b9u + (h << 6) + (h >> 2));
            h ^= (static_cast<size_t>(k.pixelSize) + 0x9e3779b9u + (h << 6) + (h >> 2));
            h ^= (static_cast<size_t>(k.rgba) + 0x9e3779b9u + (h << 6) + (h >> 2));
            return h;
        }
    };

    struct CachedTexture {
        SDL_Texture* texture{nullptr};
        int width{0};
        int height{0};
        std::list<TextureKey>::iterator lruIt;
    };

    TTF_Font* getFont(FontRole role, int pixelSize);
    bool loadFontBuffer(const std::string& path, std::string& outBytes);
    const CachedTexture* getOrRender(Renderer& renderer, FontRole role, int pixelSize,
                                     std::string_view text, Color color);

    std::string regularBytes_;
    std::string mediumBytes_;
    std::string semiBoldBytes_;
    bool initialized_{false};

    std::unordered_map<FontKey, TTF_Font*, FontKeyHash> fonts_;
    std::list<TextureKey> lruOrder_;
    std::unordered_map<TextureKey, CachedTexture, TextureKeyHash> cache_;

    uint64_t cacheHits_{0};
    uint64_t cacheMisses_{0};
};

} // namespace notepad
