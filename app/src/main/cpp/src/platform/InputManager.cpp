#include "platform/InputManager.hpp"

#include <cmath>

namespace notepad {

namespace {
constexpr uint64_t kMultiTapWindowMs = 360;
constexpr float kMultiTapRadiusPx = 42.0f;
} // namespace

void InputManager::recordTap(float x, float y, uint64_t nowMs) noexcept {
    if ((nowMs - lastTapMs_) <= kMultiTapWindowMs &&
        std::hypot(x - lastTapX_, y - lastTapY_) <= kMultiTapRadiusPx) {
        tapCount_ = (tapCount_ % 3) + 1;
    } else {
        tapCount_ = 1;
    }
    lastTapMs_ = nowMs;
    lastTapX_ = x;
    lastTapY_ = y;
}

void InputManager::updateVelocity(float y, uint64_t nowMs) noexcept {
    const uint64_t dtMs = (nowMs > lastMoveMs_) ? (nowMs - lastMoveMs_) : 0;
    if (dtMs > 0 && dtMs < 120) {
        const float instV = -(y - lastY_) / (static_cast<float>(dtMs) / 1000.0f);
        velocityY_ = velocityY_ * 0.45f + instV * 0.55f;
    } else if (dtMs >= 120) {
        velocityY_ = 0.0f;
    }
    lastMoveMs_ = nowMs;
}

bool InputManager::translatePointer(const SDL_Event& event, PointerEvent& out, uint64_t nowMs) noexcept {
    switch (event.type) {
        case SDL_FINGERDOWN: {
            if (pointerActive_) return false;
            pointerActive_ = true;
            activeIsTouch_ = true;
            activeFinger_ = event.tfinger.fingerId;
            const float x = event.tfinger.x * static_cast<float>(windowW_);
            const float y = event.tfinger.y * static_cast<float>(windowH_);
            lastX_ = x;
            lastY_ = y;
            lastMoveMs_ = nowMs;
            velocityY_ = 0.0f;
            recordTap(x, y, nowMs);
            out = PointerEvent{PointerPhase::Down, x, y, 0.0f, 0.0f, tapCount_, true};
            return true;
        }
        case SDL_FINGERMOTION: {
            if (!pointerActive_ || !activeIsTouch_ || event.tfinger.fingerId != activeFinger_) {
                return false;
            }
            const float x = event.tfinger.x * static_cast<float>(windowW_);
            const float y = event.tfinger.y * static_cast<float>(windowH_);
            const float dx = x - lastX_;
            const float dy = y - lastY_;
            updateVelocity(y, nowMs);
            lastX_ = x;
            lastY_ = y;
            out = PointerEvent{PointerPhase::Move, x, y, dx, dy, tapCount_, true};
            return true;
        }
        case SDL_FINGERUP: {
            if (!pointerActive_ || !activeIsTouch_ || event.tfinger.fingerId != activeFinger_) {
                return false;
            }
            const float x = event.tfinger.x * static_cast<float>(windowW_);
            const float y = event.tfinger.y * static_cast<float>(windowH_);
            pointerActive_ = false;
            activeIsTouch_ = false;
            out = PointerEvent{PointerPhase::Up, x, y, x - lastX_, y - lastY_, tapCount_, true};
            return true;
        }
        case SDL_MOUSEBUTTONDOWN: {
            if (event.button.which == SDL_TOUCH_MOUSEID || event.button.button != SDL_BUTTON_LEFT) {
                return false;
            }
            pointerActive_ = true;
            activeIsTouch_ = false;
            const float x = static_cast<float>(event.button.x);
            const float y = static_cast<float>(event.button.y);
            lastX_ = x;
            lastY_ = y;
            lastMoveMs_ = nowMs;
            velocityY_ = 0.0f;
            recordTap(x, y, nowMs);
            out = PointerEvent{PointerPhase::Down, x, y, 0.0f, 0.0f, tapCount_, false};
            return true;
        }
        case SDL_MOUSEMOTION: {
            if (event.motion.which == SDL_TOUCH_MOUSEID || !pointerActive_ || activeIsTouch_) {
                return false;
            }
            const float x = static_cast<float>(event.motion.x);
            const float y = static_cast<float>(event.motion.y);
            const float dx = x - lastX_;
            const float dy = y - lastY_;
            updateVelocity(y, nowMs);
            lastX_ = x;
            lastY_ = y;
            out = PointerEvent{PointerPhase::Move, x, y, dx, dy, tapCount_, false};
            return true;
        }
        case SDL_MOUSEBUTTONUP: {
            if (event.button.which == SDL_TOUCH_MOUSEID || event.button.button != SDL_BUTTON_LEFT || activeIsTouch_) {
                return false;
            }
            const float x = static_cast<float>(event.button.x);
            const float y = static_cast<float>(event.button.y);
            pointerActive_ = false;
            out = PointerEvent{PointerPhase::Up, x, y, x - lastX_, y - lastY_, tapCount_, false};
            return true;
        }
        default:
            return false;
    }
}

} // namespace notepad
