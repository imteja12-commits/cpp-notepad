#pragma once

#include "core/Types.hpp"

#include <SDL.h>
#include <cstdint>
#include <vector>

namespace notepad {

// Thin RAII wrapper over SDL_Renderer with reusable geometry buffers (zero steady-state allocs).
class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(SDL_Window* window);
    bool initSoftware(SDL_Surface* surface);
    void shutdown() noexcept;

    SDL_Renderer* raw() const noexcept { return renderer_; }
    bool isValid() const noexcept { return renderer_ != nullptr; }
    bool isAccelerated() const noexcept { return accelerated_; }
    bool isVsyncEnabled() const noexcept { return vsync_; }
    const char* backendName() const noexcept { return backendName_; }

    void queryOutputSize(int& width, int& height) const noexcept;
    uint64_t drawCallCount() const noexcept { return drawCalls_; }

    void beginFrame(Color clearColor) noexcept;
    void endFrame() noexcept;

    void setClipRect(const RectF& rect) noexcept;
    void clearClipRect() noexcept;

    void fillRect(const RectF& rect, Color color) noexcept;
    void strokeRect(const RectF& rect, float thickness, Color color) noexcept;
    void fillRoundedRect(const RectF& rect, float radius, Color color);
    void strokeRoundedRect(const RectF& rect, float radius, float thickness, Color color);
    void drawSoftShadow(const RectF& rect, float radius, float spread, Color baseColor);
    void fillCircle(float cx, float cy, float radius, Color color);
    void drawLine(float x1, float y1, float x2, float y2, float thickness, Color color);

    void drawTexture(SDL_Texture* tex, const RectF& dst, uint8_t alpha = 255) noexcept;
    void drawTextureTinted(SDL_Texture* tex, const RectF& dst, Color tint) noexcept;

private:
    void buildRoundedRectVertices(const RectF& rect, float radius, Color color, int arcSegments);

    SDL_Renderer* renderer_{nullptr};
    bool ownsRenderer_{false};
    bool accelerated_{false};
    bool vsync_{false};
    const char* backendName_{"uninitialized"};
    uint64_t drawCalls_{0};

    // Reusable scratch buffers to eliminate per-frame heap allocations.
    std::vector<SDL_Vertex> vertices_;
    std::vector<int> indices_;
};

} // namespace notepad
