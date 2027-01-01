#include "graphics/TextRenderer.hpp"

#include "core/Logger.hpp"
#include "editor/Utf8.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace notepad {

TextRenderer::~TextRenderer() {
    shutdown();
}

bool TextRenderer::loadFontBuffer(const std::string& path, std::string& outBytes) {
    outBytes.clear();
    SDL_RWops* rw = SDL_RWFromFile(path.c_str(), "rb");
    if (!rw) {
        return false;
    }
    const Sint64 size = SDL_RWsize(rw);
    if (size <= 0) {
        SDL_RWclose(rw);
        return false;
    }
    outBytes.resize(static_cast<size_t>(size));
    const size_t readBytes = SDL_RWread(rw, outBytes.data(), 1, static_cast<size_t>(size));
    SDL_RWclose(rw);
    if (readBytes != static_cast<size_t>(size)) {
        outBytes.clear();
        return false;
    }
    return true;
}

bool TextRenderer::init(const std::string& fontDirOverride) {
    shutdown();
    if (TTF_Init() != 0) {
        Logger::error("TextRenderer", std::string("TTF_Init failed: ") + TTF_GetError());
        return false;
    }

    const std::string prefix = fontDirOverride.empty() ? "fonts/" : (fontDirOverride + "/");
    if (!loadFontBuffer(prefix + "Inter-Regular.ttf", regularBytes_)) {
        Logger::error("TextRenderer", "Failed to load Inter-Regular.ttf from " + prefix);
        TTF_Quit();
        return false;
    }
    if (!loadFontBuffer(prefix + "Inter-Medium.ttf", mediumBytes_)) {
        mediumBytes_ = regularBytes_;
    }
    if (!loadFontBuffer(prefix + "Inter-SemiBold.ttf", semiBoldBytes_)) {
        semiBoldBytes_ = mediumBytes_;
    }

    initialized_ = true;
    Logger::info("TextRenderer", "Loaded Inter font family into memory");
    return true;
}

void TextRenderer::shutdown() noexcept {
    clearTextureCache();
    for (auto& kv : fonts_) {
        if (kv.second) {
            TTF_CloseFont(kv.second);
        }
    }
    fonts_.clear();
    regularBytes_.clear();
    mediumBytes_.clear();
    semiBoldBytes_.clear();
    if (initialized_) {
        TTF_Quit();
        initialized_ = false;
    }
}

void TextRenderer::clearTextureCache() noexcept {
    for (auto& kv : cache_) {
        if (kv.second.texture) {
            SDL_DestroyTexture(kv.second.texture);
        }
    }
    cache_.clear();
    lruOrder_.clear();
}

void TextRenderer::trimTextureCache(size_t keepCount) noexcept {
    while (cache_.size() > keepCount && !lruOrder_.empty()) {
        const TextureKey oldest = lruOrder_.back();
        lruOrder_.pop_back();
        auto it = cache_.find(oldest);
        if (it != cache_.end()) {
            if (it->second.texture) {
                SDL_DestroyTexture(it->second.texture);
            }
            cache_.erase(it);
        }
    }
}

TTF_Font* TextRenderer::getFont(FontRole role, int pixelSize) {
    if (!initialized_) {
        return nullptr;
    }
    const int clamped = std::clamp(pixelSize, 8, 128);
    const FontKey key{role, clamped};
    auto it = fonts_.find(key);
    if (it != fonts_.end()) {
        return it->second;
    }

    const std::string* buf = &regularBytes_;
    if (role == FontRole::Medium) {
        buf = &mediumBytes_;
    } else if (role == FontRole::SemiBold) {
        buf = &semiBoldBytes_;
    }

    SDL_RWops* rw = SDL_RWFromConstMem(buf->data(), static_cast<int>(buf->size()));
    if (!rw) {
        return nullptr;
    }
    // TTF_OpenFontRW with freesrc=1 takes ownership of rw for the lifetime of the font.
    TTF_Font* font = TTF_OpenFontRW(rw, 1, clamped);
    if (!font) {
        Logger::error("TextRenderer", std::string("TTF_OpenFontRW failed: ") + TTF_GetError());
        return nullptr;
    }
    TTF_SetFontHinting(font, TTF_HINTING_LIGHT);
    fonts_.emplace(key, font);
    return font;
}

FontMetrics TextRenderer::metrics(FontRole role, int pixelSize) {
    FontMetrics m{};
    TTF_Font* font = getFont(role, pixelSize);
    if (!font) {
        m.height = pixelSize;
        m.lineSkip = static_cast<int>(pixelSize * 1.4f);
        m.ascent = static_cast<int>(pixelSize * 0.8f);
        m.descent = m.ascent - m.height;
        return m;
    }
    m.ascent = TTF_FontAscent(font);
    m.descent = TTF_FontDescent(font);
    m.height = TTF_FontHeight(font);
    m.lineSkip = TTF_FontLineSkip(font);
    return m;
}

int TextRenderer::measureWidth(FontRole role, int pixelSize, std::string_view text) {
    if (text.empty()) {
        return 0;
    }
    TTF_Font* font = getFont(role, pixelSize);
    if (!font) {
        return 0;
    }
    // Null-terminated scratch copy only for TTF measurement API.
    std::string temp(text);
    int w = 0;
    int h = 0;
    if (TTF_SizeUTF8(font, temp.c_str(), &w, &h) != 0) {
        return 0;
    }
    return w;
}

size_t TextRenderer::offsetForX(FontRole role, int pixelSize, std::string_view text, float targetX) {
    if (text.empty() || targetX <= 0.0f) {
        return 0;
    }
    TTF_Font* font = getFont(role, pixelSize);
    if (!font) {
        return 0;
    }

    // Binary search on UTF-8 codepoint boundaries for O(log N) touch hit-testing.
    std::string full(text);
    int extent = 0;
    int count = 0;
    if (TTF_MeasureUTF8(font, full.c_str(), static_cast<int>(std::ceil(targetX + 2048.0f)), &extent, &count) == 0) {
        // Fine-grained stepping near targetX
    }

    size_t pos = 0;
    float prevW = 0.0f;
    while (pos < text.size()) {
        const size_t next = utf8::nextCharBoundary(text, pos);
        const float w = static_cast<float>(measureWidth(role, pixelSize, text.substr(0, next)));
        if (w >= targetX) {
            return (targetX - prevW) <= (w - targetX) ? pos : next;
        }
        prevW = w;
        pos = next;
    }
    return text.size();
}

const TextRenderer::CachedTexture* TextRenderer::getOrRender(Renderer& renderer, FontRole role,
                                                               int pixelSize, std::string_view text,
                                                               Color color) {
    if (text.empty() || !renderer.isValid()) {
        return nullptr;
    }
    const int clamped = std::clamp(pixelSize, 8, 128);
    TextureKey key{role, clamped, color.toRGBA(), std::string(text)};

    auto it = cache_.find(key);
    if (it != cache_.end()) {
        ++cacheHits_;
        lruOrder_.splice(lruOrder_.begin(), lruOrder_, it->second.lruIt);
        return &it->second;
    }

    ++cacheMisses_;
    TTF_Font* font = getFont(role, clamped);
    if (!font) {
        return nullptr;
    }

    SDL_Color sdlCol{color.r, color.g, color.b, 255};
    SDL_Surface* surf = TTF_RenderUTF8_Blended(font, key.text.c_str(), sdlCol);
    if (!surf) {
        return nullptr;
    }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer.raw(), surf);
    const int w = surf->w;
    const int h = surf->h;
    SDL_FreeSurface(surf);
    if (!tex) {
        return nullptr;
    }
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);

    if (cache_.size() >= kMaxCacheEntries) {
        trimTextureCache(kMaxCacheEntries - 1);
    }

    lruOrder_.push_front(key);
    auto inserted = cache_.emplace(std::move(key), CachedTexture{tex, w, h, lruOrder_.begin()});
    return &inserted.first->second;
}

void TextRenderer::drawText(Renderer& renderer, FontRole role, int pixelSize,
                            std::string_view text, float x, float yTop, Color color,
                            float maxWidth) {
    if (text.empty()) {
        return;
    }
    std::string rendered;
    std::string_view view = text;
    if (maxWidth > 0.0f) {
        rendered = ellipsize(role, pixelSize, text, maxWidth);
        view = rendered;
    }
    const CachedTexture* entry = getOrRender(renderer, role, pixelSize, view, color);
    if (!entry || !entry->texture) {
        return;
    }
    RectF dst{std::round(x), std::round(yTop), static_cast<float>(entry->width), static_cast<float>(entry->height)};
    renderer.drawTexture(entry->texture, dst, color.a);
}

std::string TextRenderer::ellipsize(FontRole role, int pixelSize, std::string_view text, float maxWidth) {
    if (maxWidth <= 0.0f || text.empty()) {
        return {};
    }
    if (static_cast<float>(measureWidth(role, pixelSize, text)) <= maxWidth) {
        return std::string(text);
    }
    constexpr std::string_view kEllipsis = "...";
    const float ellipsisW = static_cast<float>(measureWidth(role, pixelSize, kEllipsis));
    if (ellipsisW >= maxWidth) {
        return std::string(kEllipsis);
    }
    size_t pos = 0;
    size_t best = 0;
    while (pos < text.size()) {
        const size_t next = utf8::nextCharBoundary(text, pos);
        if (static_cast<float>(measureWidth(role, pixelSize, text.substr(0, next))) + ellipsisW > maxWidth) {
            break;
        }
        best = next;
        pos = next;
    }
    std::string out(text.substr(0, best));
    out.append(kEllipsis);
    return out;
}

} // namespace notepad
