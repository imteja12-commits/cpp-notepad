#include "graphics/IconRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace notepad {

namespace {

// Minimal signed-distance-field (SDF) canvas in a 24x24 logical viewbox for crisp icons.
struct SdfCanvas {
    int size;
    std::vector<float> alpha;

    explicit SdfCanvas(int px) : size(px), alpha(static_cast<size_t>(px * px), 0.0f) {}

    void blendDist(float px, float py, float dist, float aaWidth = 0.9f) {
        const float a = std::clamp(0.5f - dist / aaWidth, 0.0f, 1.0f);
        if (a <= 0.0f) return;
        const int ix = static_cast<int>(px);
        const int iy = static_cast<int>(py);
        if (ix < 0 || iy < 0 || ix >= size || iy >= size) return;
        float& dst = alpha[static_cast<size_t>(iy * size + ix)];
        dst = std::max(dst, a);
    }

    static float distSegment(float px, float py, float x1, float y1, float x2, float y2) noexcept {
        const float vx = x2 - x1;
        const float vy = y2 - y1;
        const float wx = px - x1;
        const float wy = py - y1;
        const float len2 = vx * vx + vy * vy;
        float t = 0.0f;
        if (len2 > 1e-6f) {
            t = std::clamp((wx * vx + wy * vy) / len2, 0.0f, 1.0f);
        }
        return std::hypot(px - (x1 + vx * t), py - (y1 + vy * t));
    }

    static float distRoundedBox(float px, float py, float cx, float cy, float hw, float hh, float r) noexcept {
        const float dx = std::fabs(px - cx) - (hw - r);
        const float dy = std::fabs(py - cy) - (hh - r);
        const float ox = std::max(dx, 0.0f);
        const float oy = std::max(dy, 0.0f);
        return std::hypot(ox, oy) + std::min(std::max(dx, dy), 0.0f) - r;
    }

    float scale() const noexcept { return static_cast<float>(size) / 24.0f; }

    void strokeLine(float x1, float y1, float x2, float y2, float strokeWidth = 1.9f) {
        const float s = scale();
        const float half = (strokeWidth * 0.5f) * s;
        const float pad = half + 1.5f;
        const int minX = std::max(0, static_cast<int>(std::floor(std::min(x1, x2) * s - pad)));
        const int maxX = std::min(size - 1, static_cast<int>(std::ceil(std::max(x1, x2) * s + pad)));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min(y1, y2) * s - pad)));
        const int maxY = std::min(size - 1, static_cast<int>(std::ceil(std::max(y1, y2) * s + pad)));
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float d = distSegment(x + 0.5f, y + 0.5f, x1 * s, y1 * s, x2 * s, y2 * s) - half;
                blendDist(static_cast<float>(x), static_cast<float>(y), d);
            }
        }
    }

    void fillCircle(float cx, float cy, float r) {
        const float s = scale();
        const float rs = r * s;
        const float pad = rs + 1.5f;
        const int minX = std::max(0, static_cast<int>(std::floor(cx * s - pad)));
        const int maxX = std::min(size - 1, static_cast<int>(std::ceil(cx * s + pad)));
        const int minY = std::max(0, static_cast<int>(std::floor(cy * s - pad)));
        const int maxY = std::min(size - 1, static_cast<int>(std::ceil(cy * s + pad)));
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float d = std::hypot((x + 0.5f) - cx * s, (y + 0.5f) - cy * s) - rs;
                blendDist(static_cast<float>(x), static_cast<float>(y), d);
            }
        }
    }

    void strokeCircle(float cx, float cy, float r, float strokeWidth = 1.9f) {
        const float s = scale();
        const float rs = r * s;
        const float half = strokeWidth * 0.5f * s;
        const float pad = rs + half + 1.5f;
        const int minX = std::max(0, static_cast<int>(std::floor(cx * s - pad)));
        const int maxX = std::min(size - 1, static_cast<int>(std::ceil(cx * s + pad)));
        const int minY = std::max(0, static_cast<int>(std::floor(cy * s - pad)));
        const int maxY = std::min(size - 1, static_cast<int>(std::ceil(cy * s + pad)));
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float d = std::fabs(std::hypot((x + 0.5f) - cx * s, (y + 0.5f) - cy * s) - rs) - half;
                blendDist(static_cast<float>(x), static_cast<float>(y), d);
            }
        }
    }

    void strokeRoundedRect(float x1, float y1, float x2, float y2, float radius, float strokeWidth = 1.85f) {
        const float s = scale();
        const float cx = (x1 + x2) * 0.5f * s;
        const float cy = (y1 + y2) * 0.5f * s;
        const float hw = (x2 - x1) * 0.5f * s;
        const float hh = (y2 - y1) * 0.5f * s;
        const float r = radius * s;
        const float half = strokeWidth * 0.5f * s;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const float d = std::fabs(distRoundedBox(x + 0.5f, y + 0.5f, cx, cy, hw, hh, r)) - half;
                blendDist(static_cast<float>(x), static_cast<float>(y), d);
            }
        }
    }

    void strokeArc(float cx, float cy, float r, float startRad, float endRad, float strokeWidth = 1.9f) {
        constexpr int kSteps = 28;
        for (int i = 0; i < kSteps; ++i) {
            const float a0 = startRad + (endRad - startRad) * (static_cast<float>(i) / kSteps);
            const float a1 = startRad + (endRad - startRad) * (static_cast<float>(i + 1) / kSteps);
            strokeLine(cx + std::cos(a0) * r, cy + std::sin(a0) * r,
                       cx + std::cos(a1) * r, cy + std::sin(a1) * r, strokeWidth);
        }
    }

    void fillCrescentMoon(float cx, float cy, float r) {
        const float s = scale();
        const float cutX = (cx + r * 0.52f) * s;
        const float cutY = (cy - r * 0.34f) * s;
        const float cutR = r * 0.86f * s;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const float px = x + 0.5f;
                const float py = y + 0.5f;
                const float dOuter = std::hypot(px - cx * s, py - cy * s) - r * s;
                const float dCut = std::hypot(px - cutX, py - cutY) - cutR;
                const float d = std::max(dOuter, -dCut);
                blendDist(static_cast<float>(x), static_cast<float>(y), d);
            }
        }
    }

    SDL_Surface* toSurface() const {
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_RGBA32);
        if (!surf) {
            return nullptr;
        }
        uint8_t* pixels = static_cast<uint8_t*>(surf->pixels);
        for (int y = 0; y < size; ++y) {
            uint8_t* row = pixels + y * surf->pitch;
            for (int x = 0; x < size; ++x) {
                const uint8_t a = static_cast<uint8_t>(std::clamp(alpha[static_cast<size_t>(y * size + x)] * 255.0f, 0.0f, 255.0f));
                row[x * 4 + 0] = 255;
                row[x * 4 + 1] = 255;
                row[x * 4 + 2] = 255;
                row[x * 4 + 3] = a;
            }
        }
        return surf;
    }
};

} // namespace

IconRenderer::~IconRenderer() {
    clearCache();
}

void IconRenderer::clearCache() noexcept {
    for (auto& kv : cache_) {
        if (kv.second) {
            SDL_DestroyTexture(kv.second);
        }
    }
    cache_.clear();
}

SDL_Surface* IconRenderer::rasterize(IconId icon, int sizePx) {
    SdfCanvas c(sizePx);
    switch (icon) {
        case IconId::Plus:
            c.strokeLine(12.0f, 5.2f, 12.0f, 18.8f, 2.0f);
            c.strokeLine(5.2f, 12.0f, 18.8f, 12.0f, 2.0f);
            break;

        case IconId::Save:
            // Minimal floppy/save outline
            c.strokeLine(5.5f, 4.5f, 15.8f, 4.5f, 1.85f);
            c.strokeLine(15.8f, 4.5f, 19.5f, 8.2f, 1.85f);
            c.strokeLine(19.5f, 8.2f, 19.5f, 18.5f, 1.85f);
            c.strokeLine(19.5f, 18.5f, 18.5f, 19.5f, 1.85f);
            c.strokeLine(18.5f, 19.5f, 5.5f, 19.5f, 1.85f);
            c.strokeLine(5.5f, 19.5f, 4.5f, 18.5f, 1.85f);
            c.strokeLine(4.5f, 18.5f, 4.5f, 5.5f, 1.85f);
            c.strokeLine(4.5f, 5.5f, 5.5f, 4.5f, 1.85f);
            // Top label cutout
            c.strokeLine(8.0f, 4.5f, 8.0f, 9.2f, 1.7f);
            c.strokeLine(8.0f, 9.2f, 15.2f, 9.2f, 1.7f);
            c.strokeLine(15.2f, 9.2f, 15.2f, 4.5f, 1.7f);
            // Bottom shutter
            c.strokeLine(7.6f, 19.5f, 7.6f, 13.6f, 1.7f);
            c.strokeLine(7.6f, 13.6f, 16.4f, 13.6f, 1.7f);
            c.strokeLine(16.4f, 13.6f, 16.4f, 19.5f, 1.7f);
            break;

        case IconId::MoreVertical:
            c.fillCircle(12.0f, 6.2f, 1.65f);
            c.fillCircle(12.0f, 12.0f, 1.65f);
            c.fillCircle(12.0f, 17.8f, 1.65f);
            break;

        case IconId::NotesList:
            c.strokeRoundedRect(4.5f, 4.0f, 19.5f, 20.0f, 2.2f, 1.8f);
            c.strokeLine(8.2f, 9.0f, 15.8f, 9.0f, 1.7f);
            c.strokeLine(8.2f, 12.5f, 15.8f, 12.5f, 1.7f);
            c.strokeLine(8.2f, 16.0f, 13.2f, 16.0f, 1.7f);
            break;

        case IconId::Undo:
            c.strokeLine(5.5f, 9.2f, 9.4f, 5.3f, 1.85f);
            c.strokeLine(5.5f, 9.2f, 9.4f, 13.1f, 1.85f);
            c.strokeLine(5.8f, 9.2f, 14.0f, 9.2f, 1.85f);
            c.strokeArc(14.0f, 13.4f, 4.2f, -1.5708f, 1.5708f, 1.85f);
            c.strokeLine(10.5f, 17.6f, 14.0f, 17.6f, 1.85f);
            break;

        case IconId::Redo:
            c.strokeLine(18.5f, 9.2f, 14.6f, 5.3f, 1.85f);
            c.strokeLine(18.5f, 9.2f, 14.6f, 13.1f, 1.85f);
            c.strokeLine(18.2f, 9.2f, 10.0f, 9.2f, 1.85f);
            c.strokeArc(10.0f, 13.4f, 4.2f, 1.5708f, 4.7124f, 1.85f);
            c.strokeLine(10.0f, 17.6f, 13.5f, 17.6f, 1.85f);
            break;

        case IconId::SelectAll:
            c.strokeRoundedRect(5.0f, 5.0f, 19.0f, 19.0f, 2.0f, 1.7f);
            c.strokeLine(8.8f, 9.5f, 15.2f, 9.5f, 1.7f);
            c.strokeLine(8.8f, 12.8f, 15.2f, 12.8f, 1.7f);
            c.strokeLine(8.8f, 16.0f, 13.0f, 16.0f, 1.7f);
            break;

        case IconId::Copy:
            c.strokeRoundedRect(8.5f, 8.5f, 19.0f, 19.5f, 2.0f, 1.75f);
            c.strokeLine(5.5f, 15.2f, 5.0f, 6.2f, 1.75f);
            c.strokeLine(5.0f, 6.2f, 6.2f, 5.0f, 1.75f);
            c.strokeLine(6.2f, 5.0f, 14.8f, 5.0f, 1.75f);
            break;

        case IconId::Cut:
            c.strokeCircle(7.2f, 17.2f, 2.4f, 1.75f);
            c.strokeCircle(16.8f, 17.2f, 2.4f, 1.75f);
            c.strokeLine(8.9f, 15.3f, 17.5f, 5.2f, 1.75f);
            c.strokeLine(15.1f, 15.3f, 6.5f, 5.2f, 1.75f);
            break;

        case IconId::Paste:
            c.strokeRoundedRect(5.5f, 6.2f, 18.5f, 19.8f, 2.0f, 1.75f);
            c.strokeRoundedRect(9.2f, 4.0f, 14.8f, 7.6f, 1.2f, 1.75f);
            c.strokeLine(9.0f, 12.4f, 15.0f, 12.4f, 1.65f);
            c.strokeLine(9.0f, 15.8f, 13.5f, 15.8f, 1.65f);
            break;

        case IconId::Moon:
            c.fillCrescentMoon(12.2f, 12.2f, 7.0f);
            break;

        case IconId::Sun: {
            c.strokeCircle(12.0f, 12.0f, 4.0f, 1.8f);
            constexpr float kPi = 3.14159265358979323846f;
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * (kPi / 4.0f);
                c.strokeLine(12.0f + std::cos(a) * 6.8f, 12.0f + std::sin(a) * 6.8f,
                             12.0f + std::cos(a) * 9.0f, 12.0f + std::sin(a) * 9.0f, 1.8f);
            }
            break;
        }

        case IconId::Trash:
            c.strokeLine(4.8f, 7.0f, 19.2f, 7.0f, 1.8f);
            c.strokeLine(9.2f, 7.0f, 9.8f, 4.6f, 1.75f);
            c.strokeLine(9.8f, 4.6f, 14.2f, 4.6f, 1.75f);
            c.strokeLine(14.2f, 4.6f, 14.8f, 7.0f, 1.75f);
            c.strokeLine(6.6f, 7.0f, 7.4f, 19.2f, 1.8f);
            c.strokeLine(7.4f, 19.2f, 16.6f, 19.2f, 1.8f);
            c.strokeLine(16.6f, 19.2f, 17.4f, 7.0f, 1.8f);
            c.strokeLine(10.3f, 10.6f, 10.3f, 15.8f, 1.6f);
            c.strokeLine(13.7f, 10.6f, 13.7f, 15.8f, 1.6f);
            break;

        case IconId::Close:
            c.strokeLine(6.2f, 6.2f, 17.8f, 17.8f, 1.95f);
            c.strokeLine(17.8f, 6.2f, 6.2f, 17.8f, 1.95f);
            break;

        case IconId::Check:
            c.strokeLine(5.2f, 12.6f, 9.8f, 17.2f, 2.0f);
            c.strokeLine(9.8f, 17.2f, 18.8f, 7.2f, 2.0f);
            break;

        case IconId::KeyboardHide:
            c.strokeRoundedRect(3.8f, 5.0f, 20.2f, 14.5f, 1.8f, 1.7f);
            c.fillCircle(7.5f, 8.6f, 0.9f);
            c.fillCircle(10.5f, 8.6f, 0.9f);
            c.fillCircle(13.5f, 8.6f, 0.9f);
            c.fillCircle(16.5f, 8.6f, 0.9f);
            c.strokeLine(8.2f, 11.8f, 15.8f, 11.8f, 1.6f);
            c.strokeLine(9.2f, 17.6f, 12.0f, 20.2f, 1.75f);
            c.strokeLine(12.0f, 20.2f, 14.8f, 17.6f, 1.75f);
            break;

        case IconId::Activity:
            c.strokeLine(3.8f, 12.5f, 7.6f, 12.5f, 1.8f);
            c.strokeLine(7.6f, 12.5f, 10.2f, 5.6f, 1.8f);
            c.strokeLine(10.2f, 5.6f, 13.8f, 18.4f, 1.8f);
            c.strokeLine(13.8f, 18.4f, 16.4f, 12.5f, 1.8f);
            c.strokeLine(16.4f, 12.5f, 20.2f, 12.5f, 1.8f);
            break;
    }
    return c.toSurface();
}

SDL_Texture* IconRenderer::getOrCreate(Renderer& renderer, IconId icon, int sizePx) {
    const int clampedSize = std::clamp(sizePx, 16, 192);
    const CacheKey key{icon, clampedSize};
    auto it = cache_.find(key);
    if (it != cache_.end()) {
        return it->second;
    }

    SDL_Surface* surf = rasterize(icon, clampedSize);
    if (!surf) {
        return nullptr;
    }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer.raw(), surf);
    SDL_FreeSurface(surf);
    if (!tex) {
        return nullptr;
    }
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
    cache_.emplace(key, tex);
    return tex;
}

void IconRenderer::drawIcon(Renderer& renderer, IconId icon, const RectF& bounds, Color tint) {
    if (!renderer.isValid() || bounds.empty()) {
        return;
    }
    const int targetPx = std::max(16, static_cast<int>(std::ceil(std::max(bounds.w, bounds.h))));
    SDL_Texture* tex = getOrCreate(renderer, icon, targetPx);
    if (!tex) {
        return;
    }
    renderer.drawTextureTinted(tex, bounds, tint);
}

} // namespace notepad
