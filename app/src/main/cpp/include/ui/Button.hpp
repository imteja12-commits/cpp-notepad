#pragma once

#include "core/ThemeManager.hpp"
#include "core/Types.hpp"
#include "graphics/IconRenderer.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/TextRenderer.hpp"

#include <functional>
#include <string>

namespace notepad {

enum class ButtonStyle {
    GhostIcon,      // Toolbar icon button (rounded press highlight)
    MenuRow,        // Full-width dropdown row with leading icon + label
    FilledAccent,   // Primary CTA button (accent fill)
    FilledDanger,   // Destructive confirm button
    Tonal,          // Secondary subtle button
    GhostText       // Minimal text button
};

class Button {
public:
    Button() = default;

    void setBounds(const RectF& bounds) noexcept { bounds_ = bounds; }
    const RectF& bounds() const noexcept { return bounds_; }

    void setStyle(ButtonStyle style) noexcept { style_ = style; }
    void setIcon(IconId icon, bool hasIcon = true) noexcept {
        icon_ = icon;
        hasIcon_ = hasIcon;
    }
    void setLabel(std::string label) { label_ = std::move(label); }
    void setTrailingLabel(std::string label) { trailingLabel_ = std::move(label); }
    void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
    bool isEnabled() const noexcept { return enabled_; }
    void setBadgeDot(bool visible) noexcept { badgeDot_ = visible; }
    void setDestructive(bool destructive) noexcept { destructive_ = destructive; }
    void setPressed(bool pressed) noexcept { pressed_ = pressed; }
    bool isPressed() const noexcept { return pressed_; }
    void setCornerRadius(float radiusPx) noexcept { cornerRadius_ = radiusPx; }
    void setFontSize(int px) noexcept { fontSizePx_ = px; }
    void setIconSize(float px) noexcept { iconSizePx_ = px; }

    void setOnClick(std::function<void()> callback) { onClick_ = std::move(callback); }

    bool hitTest(float x, float y) const noexcept { return enabled_ && bounds_.contains(x, y); }
    void trigger() const {
        if (enabled_ && onClick_) {
            onClick_();
        }
    }

    void render(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                const ThemeColors& theme, float density) const;

private:
    RectF bounds_{};
    ButtonStyle style_{ButtonStyle::GhostIcon};
    IconId icon_{IconId::Plus};
    bool hasIcon_{false};
    std::string label_;
    std::string trailingLabel_;
    bool enabled_{true};
    bool badgeDot_{false};
    bool destructive_{false};
    bool pressed_{false};
    float cornerRadius_{8.0f};
    int fontSizePx_{15};
    float iconSizePx_{22.0f};
    std::function<void()> onClick_;
};

} // namespace notepad
