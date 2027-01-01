#include "graphics/Renderer.hpp"

#include "core/Logger.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace notepad {

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kHalfPi = kPi * 0.5f;
} // namespace

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::init(SDL_Window* window) {
    shutdown();
    if (!window) {
        return false;
    }

    // Prefer hardware-accelerated VSync renderer.
    renderer_ = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        Logger::warn("Renderer", std::string("Accelerated+VSync renderer failed: ") + SDL_GetError());
        renderer_ = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    }
    if (!renderer_) {
        Logger::warn("Renderer", std::string("Accelerated renderer failed: ") + SDL_GetError());
        renderer_ = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer_) {
        Logger::error("Renderer", std::string("All SDL renderers failed: ") + SDL_GetError());
        return false;
    }

    ownsRenderer_ = true;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);

    SDL_RendererInfo info{};
    if (SDL_GetRendererInfo(renderer_, &info) == 0) {
        backendName_ = info.name ? info.name : "unknown";
        accelerated_ = (info.flags & SDL_RENDERER_ACCELERATED) != 0;
        vsync_ = (info.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
    } else {
        backendName_ = "unknown";
        accelerated_ = false;
        vsync_ = false;
    }

    vertices_.reserve(256);
    indices_.reserve(512);

    Logger::info("Renderer",
                 std::string("Initialized backend=") + backendName_ +
                     " accelerated=" + (accelerated_ ? "true" : "false") +
                     " vsync=" + (vsync_ ? "true" : "false"));
    return true;
}

bool Renderer::initSoftware(SDL_Surface* surface) {
    shutdown();
    if (!surface) {
        return false;
    }
    renderer_ = SDL_CreateSoftwareRenderer(surface);
    if (!renderer_) {
        return false;
    }
    ownsRenderer_ = true;
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_RendererInfo info{};
    if (SDL_GetRendererInfo(renderer_, &info) == 0) {
        backendName_ = info.name ? info.name : "software";
        accelerated_ = (info.flags & SDL_RENDERER_ACCELERATED) != 0;
        vsync_ = false;
    }
    vertices_.reserve(256);
    indices_.reserve(512);
    return true;
}

void Renderer::shutdown() noexcept {
    if (renderer_ && ownsRenderer_) {
        SDL_DestroyRenderer(renderer_);
    }
    renderer_ = nullptr;
    ownsRenderer_ = false;
    accelerated_ = false;
    vsync_ = false;
    backendName_ = "uninitialized";
}

void Renderer::queryOutputSize(int& width, int& height) const noexcept {
    width = 0;
    height = 0;
    if (renderer_) {
        SDL_GetRendererOutputSize(renderer_, &width, &height);
    }
}

void Renderer::beginFrame(Color clearColor) noexcept {
    drawCalls_ = 0;
    if (!renderer_) {
        return;
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, clearColor.r, clearColor.g, clearColor.b, clearColor.a);
    SDL_RenderClear(renderer_);
    ++drawCalls_;
}

void Renderer::endFrame() noexcept {
    if (renderer_) {
        SDL_RenderPresent(renderer_);
    }
}

void Renderer::setClipRect(const RectF& rect) noexcept {
    if (!renderer_) {
        return;
    }
    SDL_Rect r{
        static_cast<int>(std::floor(rect.x)),
        static_cast<int>(std::floor(rect.y)),
        std::max(0, static_cast<int>(std::ceil(rect.right()) - std::floor(rect.x))),
        std::max(0, static_cast<int>(std::ceil(rect.bottom()) - std::floor(rect.y)))
    };
    SDL_RenderSetClipRect(renderer_, &r);
}

void Renderer::clearClipRect() noexcept {
    if (renderer_) {
        SDL_RenderSetClipRect(renderer_, nullptr);
    }
}

void Renderer::fillRect(const RectF& rect, Color color) noexcept {
    if (!renderer_ || rect.empty() || color.a == 0) {
        return;
    }
    SDL_FRect r{rect.x, rect.y, rect.w, rect.h};
    SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
    SDL_RenderFillRectF(renderer_, &r);
    ++drawCalls_;
}

void Renderer::strokeRect(const RectF& rect, float thickness, Color color) noexcept {
    if (!renderer_ || rect.empty() || thickness <= 0.0f || color.a == 0) {
        return;
    }
    fillRect(RectF{rect.x, rect.y, rect.w, thickness}, color);
    fillRect(RectF{rect.x, rect.bottom() - thickness, rect.w, thickness}, color);
    fillRect(RectF{rect.x, rect.y + thickness, thickness, std::max(0.0f, rect.h - thickness * 2.0f)}, color);
    fillRect(RectF{rect.right() - thickness, rect.y + thickness, thickness, std::max(0.0f, rect.h - thickness * 2.0f)}, color);
}

void Renderer::buildRoundedRectVertices(const RectF& rect, float radius, Color color, int arcSegments) {
    vertices_.clear();
    indices_.clear();

    const float r = std::clamp(radius, 0.0f, std::min(rect.w, rect.h) * 0.5f);
    SDL_Color sdlCol{color.r, color.g, color.b, color.a};

    const float cx = rect.x + rect.w * 0.5f;
    const float cy = rect.y + rect.h * 0.5f;
    vertices_.push_back(SDL_Vertex{{cx, cy}, sdlCol, {0.0f, 0.0f}});

    struct Corner {
        float ox;
        float oy;
        float startAngle;
    };
    const Corner corners[4] = {
        {rect.right() - r, rect.y + r,        -kHalfPi},
        {rect.right() - r, rect.bottom() - r,  0.0f},
        {rect.x + r,       rect.bottom() - r,  kHalfPi},
        {rect.x + r,       rect.y + r,         kPi}
    };

    for (const auto& c : corners) {
        for (int i = 0; i <= arcSegments; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(arcSegments);
            const float angle = c.startAngle + t * kHalfPi;
            const float px = c.ox + std::cos(angle) * r;
            const float py = c.oy + std::sin(angle) * r;
            vertices_.push_back(SDL_Vertex{{px, py}, sdlCol, {0.0f, 0.0f}});
        }
    }

    const int ringCount = static_cast<int>(vertices_.size()) - 1;
    for (int i = 0; i < ringCount; ++i) {
        indices_.push_back(0);
        indices_.push_back(1 + i);
        indices_.push_back(1 + ((i + 1) % ringCount));
    }
}

void Renderer::fillRoundedRect(const RectF& rect, float radius, Color color) {
    if (!renderer_ || rect.empty() || color.a == 0) {
        return;
    }
    if (radius <= 0.5f) {
        fillRect(rect, color);
        return;
    }
    const int segs = (radius > 16.0f) ? 8 : 5;
    buildRoundedRectVertices(rect, radius, color, segs);
    SDL_RenderGeometry(renderer_, nullptr,
                       vertices_.data(), static_cast<int>(vertices_.size()),
                       indices_.data(), static_cast<int>(indices_.size()));
    ++drawCalls_;
}

void Renderer::strokeRoundedRect(const RectF& rect, float radius, float thickness, Color color) {
    if (!renderer_ || rect.empty() || thickness <= 0.0f || color.a == 0) {
        return;
    }
    if (radius <= 0.5f) {
        strokeRect(rect, thickness, color);
        return;
    }

    vertices_.clear();
    indices_.clear();

    const float rOuter = std::clamp(radius, 0.0f, std::min(rect.w, rect.h) * 0.5f);
    const float rInner = std::max(0.0f, rOuter - thickness);
    const int segs = (radius > 16.0f) ? 8 : 5;
    SDL_Color sdlCol{color.r, color.g, color.b, color.a};

    struct Corner {
        float ox;
        float oy;
        float startAngle;
    };
    const Corner corners[4] = {
        {rect.right() - rOuter, rect.y + rOuter,        -kHalfPi},
        {rect.right() - rOuter, rect.bottom() - rOuter,  0.0f},
        {rect.x + rOuter,       rect.bottom() - rOuter,  kHalfPi},
        {rect.x + rOuter,       rect.y + rOuter,         kPi}
    };

    for (const auto& c : corners) {
        for (int i = 0; i <= segs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            const float angle = c.startAngle + t * kHalfPi;
            const float cosA = std::cos(angle);
            const float sinA = std::sin(angle);
            vertices_.push_back(SDL_Vertex{{c.ox + cosA * rOuter, c.oy + sinA * rOuter}, sdlCol, {0.0f, 0.0f}});
            vertices_.push_back(SDL_Vertex{{c.ox + cosA * rInner, c.oy + sinA * rInner}, sdlCol, {0.0f, 0.0f}});
        }
    }

    const int pairs = static_cast<int>(vertices_.size()) / 2;
    for (int i = 0; i < pairs; ++i) {
        const int next = (i + 1) % pairs;
        const int o0 = i * 2;
        const int i0 = i * 2 + 1;
        const int o1 = next * 2;
        const int i1 = next * 2 + 1;
        indices_.push_back(o0);
        indices_.push_back(i0);
        indices_.push_back(o1);
        indices_.push_back(o1);
        indices_.push_back(i0);
        indices_.push_back(i1);
    }

    SDL_RenderGeometry(renderer_, nullptr,
                       vertices_.data(), static_cast<int>(vertices_.size()),
                       indices_.data(), static_cast<int>(indices_.size()));
    ++drawCalls_;
}

void Renderer::drawSoftShadow(const RectF& rect, float radius, float spread, Color baseColor) {
    if (!renderer_ || rect.empty() || spread <= 0.0f || baseColor.a == 0) {
        return;
    }
    constexpr int kLayers = 4;
    for (int i = kLayers; i >= 1; --i) {
        const float frac = static_cast<float>(i) / static_cast<float>(kLayers);
        const float pad = spread * frac;
        const float yOffset = spread * 0.28f * frac;
        const uint8_t alpha = static_cast<uint8_t>(
            std::max(1.0f, static_cast<float>(baseColor.a) * (1.0f - frac * 0.72f) * 0.42f));
        RectF shadowRect{rect.x - pad, rect.y - pad * 0.5f + yOffset, rect.w + pad * 2.0f, rect.h + pad * 1.5f};
        fillRoundedRect(shadowRect, radius + pad * 0.5f, baseColor.withAlpha(alpha));
    }
}

void Renderer::fillCircle(float cx, float cy, float radius, Color color) {
    if (!renderer_ || radius <= 0.0f || color.a == 0) {
        return;
    }
    vertices_.clear();
    indices_.clear();
    const int segments = (radius > 10.0f) ? 24 : 14;
    SDL_Color sdlCol{color.r, color.g, color.b, color.a};
    vertices_.push_back(SDL_Vertex{{cx, cy}, sdlCol, {0.0f, 0.0f}});
    for (int i = 0; i < segments; ++i) {
        const float angle = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segments);
        vertices_.push_back(SDL_Vertex{{cx + std::cos(angle) * radius, cy + std::sin(angle) * radius}, sdlCol, {0.0f, 0.0f}});
    }
    for (int i = 0; i < segments; ++i) {
        indices_.push_back(0);
        indices_.push_back(1 + i);
        indices_.push_back(1 + ((i + 1) % segments));
    }
    SDL_RenderGeometry(renderer_, nullptr,
                       vertices_.data(), static_cast<int>(vertices_.size()),
                       indices_.data(), static_cast<int>(indices_.size()));
    ++drawCalls_;
}

void Renderer::drawLine(float x1, float y1, float x2, float y2, float thickness, Color color) {
    if (!renderer_ || thickness <= 0.0f || color.a == 0) {
        return;
    }
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float len = std::hypot(dx, dy);
    if (len < 0.001f) {
        fillCircle(x1, y1, thickness * 0.5f, color);
        return;
    }
    const float nx = (-dy / len) * (thickness * 0.5f);
    const float ny = (dx / len) * (thickness * 0.5f);
    SDL_Color sdlCol{color.r, color.g, color.b, color.a};
    const SDL_Vertex verts[4] = {
        {{x1 + nx, y1 + ny}, sdlCol, {0.0f, 0.0f}},
        {{x1 - nx, y1 - ny}, sdlCol, {0.0f, 0.0f}},
        {{x2 - nx, y2 - ny}, sdlCol, {0.0f, 0.0f}},
        {{x2 + nx, y2 + ny}, sdlCol, {0.0f, 0.0f}}
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer_, nullptr, verts, 4, idx, 6);
    ++drawCalls_;
}

void Renderer::drawTexture(SDL_Texture* tex, const RectF& dst, uint8_t alpha) noexcept {
    if (!renderer_ || !tex || dst.empty() || alpha == 0) {
        return;
    }
    SDL_SetTextureColorMod(tex, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex, alpha);
    SDL_FRect r{dst.x, dst.y, dst.w, dst.h};
    SDL_RenderCopyF(renderer_, tex, nullptr, &r);
    ++drawCalls_;
}

void Renderer::drawTextureTinted(SDL_Texture* tex, const RectF& dst, Color tint) noexcept {
    if (!renderer_ || !tex || dst.empty() || tint.a == 0) {
        return;
    }
    SDL_SetTextureColorMod(tex, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(tex, tint.a);
    SDL_FRect r{dst.x, dst.y, dst.w, dst.h};
    SDL_RenderCopyF(renderer_, tex, nullptr, &r);
    ++drawCalls_;
}

} // namespace notepad
