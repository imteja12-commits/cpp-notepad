#pragma once

#include <algorithm>
#include <cstdint>

namespace notepad {

struct Color {
    uint8_t r{0};
    uint8_t g{0};
    uint8_t b{0};
    uint8_t a{255};

    static constexpr Color fromHex(uint32_t rgb, uint8_t alpha = 255) noexcept {
        return Color{
            static_cast<uint8_t>((rgb >> 16) & 0xFFu),
            static_cast<uint8_t>((rgb >> 8) & 0xFFu),
            static_cast<uint8_t>(rgb & 0xFFu),
            alpha
        };
    }

    constexpr Color withAlpha(uint8_t alpha) const noexcept {
        return Color{r, g, b, alpha};
    }

    constexpr uint32_t toRGBA() const noexcept {
        return (static_cast<uint32_t>(r) << 24) |
               (static_cast<uint32_t>(g) << 16) |
               (static_cast<uint32_t>(b) << 8) |
               static_cast<uint32_t>(a);
    }

    constexpr bool operator==(const Color& other) const noexcept {
        return r == other.r && g == other.g && b == other.b && a == other.a;
    }

    constexpr bool operator!=(const Color& other) const noexcept {
        return !(*this == other);
    }
};

struct RectF {
    float x{0.0f};
    float y{0.0f};
    float w{0.0f};
    float h{0.0f};

    constexpr float right() const noexcept { return x + w; }
    constexpr float bottom() const noexcept { return y + h; }
    constexpr bool empty() const noexcept { return w <= 0.0f || h <= 0.0f; }

    constexpr bool contains(float px, float py) const noexcept {
        return px >= x && px < (x + w) && py >= y && py < (y + h);
    }

    constexpr RectF inset(float horizontal, float vertical) const noexcept {
        return RectF{
            x + horizontal,
            y + vertical,
            std::max(0.0f, w - horizontal * 2.0f),
            std::max(0.0f, h - vertical * 2.0f)
        };
    }
};

struct Insets {
    float top{0.0f};
    float right{0.0f};
    float bottom{0.0f};
    float left{0.0f};
    float imeBottom{0.0f};

    constexpr float effectiveBottom() const noexcept {
        return imeBottom > bottom ? imeBottom : bottom;
    }

    constexpr bool operator==(const Insets& other) const noexcept {
        return top == other.top && right == other.right &&
               bottom == other.bottom && left == other.left &&
               imeBottom == other.imeBottom;
    }

    constexpr bool operator!=(const Insets& other) const noexcept {
        return !(*this == other);
    }
};

struct Vec2 {
    float x{0.0f};
    float y{0.0f};
};

} // namespace notepad
