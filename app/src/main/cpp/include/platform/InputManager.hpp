#pragma once

#include <SDL.h>
#include <cstdint>

namespace notepad {

enum class PointerPhase {
    Down,
    Move,
    Up
};

struct PointerEvent {
    PointerPhase phase{PointerPhase::Down};
    float x{0.0f};
    float y{0.0f};
    float dx{0.0f};
    float dy{0.0f};
    int tapCount{1};
    bool isTouch{false};
};

// Normalizes SDL mouse and touch input into unified pixel coordinates with multi-tap detection.
class InputManager {
public:
    InputManager() = default;

    void setWindowSize(int width, int height) noexcept {
        windowW_ = width;
        windowH_ = height;
    }

    // Converts SDL event to unified PointerEvent. Returns true if event was a pointer event.
    bool translatePointer(const SDL_Event& event, PointerEvent& out, uint64_t nowMs) noexcept;

    float lastVelocityY() const noexcept { return velocityY_; }
    void resetVelocity() noexcept { velocityY_ = 0.0f; }

private:
    void recordTap(float x, float y, uint64_t nowMs) noexcept;
    void updateVelocity(float y, uint64_t nowMs) noexcept;

    int windowW_{1};
    int windowH_{1};

    bool pointerActive_{false};
    bool activeIsTouch_{false};
    SDL_FingerID activeFinger_{0};
    float lastX_{0.0f};
    float lastY_{0.0f};
    uint64_t lastMoveMs_{0};
    float velocityY_{0.0f};

    uint64_t lastTapMs_{0};
    float lastTapX_{0.0f};
    float lastTapY_{0.0f};
    int tapCount_{0};
};

} // namespace notepad
