#include "ui/Button.hpp"

#include <algorithm>
#include <cmath>

namespace notepad {

void Button::render(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                    const ThemeColors& theme, float density) const {
    if (bounds_.empty()) {
        return;
    }
    const float radius = cornerRadius_ * density;
    const uint8_t disabledAlpha = enabled_ ? 255 : 105;

    switch (style_) {
        case ButtonStyle::GhostIcon: {
            if (pressed_ && enabled_) {
                const float inset = 4.0f * density;
                renderer.fillRoundedRect(bounds_.inset(inset, inset), radius, theme.buttonPressed);
            }
            if (hasIcon_) {
                const float sz = iconSizePx_ * density;
                RectF iconRect{
                    bounds_.x + (bounds_.w - sz) * 0.5f,
                    bounds_.y + (bounds_.h - sz) * 0.5f,
                    sz, sz
                };
                Color tint = destructive_ ? theme.danger : theme.primaryText;
                tint = tint.withAlpha(disabledAlpha);
                icons.drawIcon(renderer, icon_, iconRect, tint);

                if (badgeDot_) {
                    const float dotR = 3.5f * density;
                    const float cx = iconRect.right() + 1.0f * density;
                    const float cy = iconRect.y - 1.0f * density;
                    renderer.fillCircle(cx, cy, dotR + 1.5f * density, theme.background);
                    renderer.fillCircle(cx, cy, dotR, theme.accent);
                }
            }
            break;
        }

        case ButtonStyle::MenuRow: {
            if (pressed_ && enabled_) {
                renderer.fillRoundedRect(bounds_.inset(4.0f * density, 2.0f * density), 6.0f * density, theme.buttonPressed);
            }
            float cursorX = bounds_.x + 14.0f * density;
            const Color fg = (destructive_ ? theme.danger : theme.primaryText).withAlpha(disabledAlpha);
            if (hasIcon_) {
                const float sz = 18.0f * density;
                RectF iconRect{cursorX, bounds_.y + (bounds_.h - sz) * 0.5f, sz, sz};
                icons.drawIcon(renderer, icon_, iconRect, fg);
                cursorX += sz + 12.0f * density;
            }
            const FontMetrics fm = text.metrics(FontRole::Medium, fontSizePx_);
            const float textY = bounds_.y + (bounds_.h - static_cast<float>(fm.height)) * 0.5f;
            float maxLabelW = bounds_.right() - cursorX - 14.0f * density;
            if (!trailingLabel_.empty()) {
                const float tw = static_cast<float>(text.measureWidth(FontRole::Body, std::max(10, fontSizePx_ - 2), trailingLabel_));
                const FontMetrics tfm = text.metrics(FontRole::Body, std::max(10, fontSizePx_ - 2));
                const float ty = bounds_.y + (bounds_.h - static_cast<float>(tfm.height)) * 0.5f;
                text.drawText(renderer, FontRole::Body, std::max(10, fontSizePx_ - 2),
                              trailingLabel_, bounds_.right() - 14.0f * density - tw, ty,
                              theme.secondaryText.withAlpha(disabledAlpha));
                maxLabelW -= (tw + 12.0f * density);
            }
            text.drawText(renderer, FontRole::Medium, fontSizePx_, label_, cursorX, textY, fg, maxLabelW);
            break;
        }

        case ButtonStyle::FilledAccent: {
            Color bg = theme.accent;
            if (!enabled_) {
                bg = theme.divider;
            } else if (pressed_) {
                bg = Color{
                    static_cast<uint8_t>(std::max(0, static_cast<int>(bg.r) - 18)),
                    static_cast<uint8_t>(std::max(0, static_cast<int>(bg.g) - 18)),
                    static_cast<uint8_t>(std::max(0, static_cast<int>(bg.b) - 18)),
                    255
                };
            }
            renderer.fillRoundedRect(bounds_, radius, bg);
            const Color fg = enabled_ ? theme.onAccent : theme.secondaryText;
            const FontMetrics fm = text.metrics(FontRole::SemiBold, fontSizePx_);
            const float labelW = static_cast<float>(text.measureWidth(FontRole::SemiBold, fontSizePx_, label_));
            const float textY = bounds_.y + (bounds_.h - static_cast<float>(fm.height)) * 0.5f;
            float totalW = labelW;
            const float iconSz = 16.0f * density;
            const float gap = 6.0f * density;
            if (hasIcon_) {
                totalW += iconSz + (label_.empty() ? 0.0f : gap);
            }
            float startX = bounds_.x + (bounds_.w - totalW) * 0.5f;
            if (hasIcon_) {
                icons.drawIcon(renderer, icon_, RectF{startX, bounds_.y + (bounds_.h - iconSz) * 0.5f, iconSz, iconSz}, fg);
                startX += iconSz + gap;
            }
            if (!label_.empty()) {
                text.drawText(renderer, FontRole::SemiBold, fontSizePx_, label_, startX, textY, fg);
            }
            break;
        }

        case ButtonStyle::FilledDanger: {
            Color bg = pressed_ ? theme.dangerPressed : theme.danger;
            if (!enabled_) {
                bg = theme.divider;
            }
            renderer.fillRoundedRect(bounds_, radius, bg);
            const Color fg = theme.mode == ThemeMode::Dark ? Color::fromHex(0x111318) : Color::fromHex(0xFFFFFF);
            const FontMetrics fm = text.metrics(FontRole::SemiBold, fontSizePx_);
            const float labelW = static_cast<float>(text.measureWidth(FontRole::SemiBold, fontSizePx_, label_));
            const float textY = bounds_.y + (bounds_.h - static_cast<float>(fm.height)) * 0.5f;
            text.drawText(renderer, FontRole::SemiBold, fontSizePx_, label_,
                          bounds_.x + (bounds_.w - labelW) * 0.5f, textY, fg);
            break;
        }

        case ButtonStyle::Tonal: {
            const Color bg = pressed_ ? theme.buttonPressed : theme.buttonHover;
            renderer.fillRoundedRect(bounds_, radius, bg);
            const Color fg = (destructive_ ? theme.danger : theme.primaryText).withAlpha(disabledAlpha);
            const FontMetrics fm = text.metrics(FontRole::Medium, fontSizePx_);
            const float labelW = static_cast<float>(text.measureWidth(FontRole::Medium, fontSizePx_, label_));
            const float textY = bounds_.y + (bounds_.h - static_cast<float>(fm.height)) * 0.5f;
            text.drawText(renderer, FontRole::Medium, fontSizePx_, label_,
                          bounds_.x + (bounds_.w - labelW) * 0.5f, textY, fg);
            break;
        }

        case ButtonStyle::GhostText: {
            if (pressed_ && enabled_) {
                renderer.fillRoundedRect(bounds_, radius, theme.buttonPressed);
            }
            const Color fg = (destructive_ ? theme.danger : theme.accent).withAlpha(disabledAlpha);
            const FontMetrics fm = text.metrics(FontRole::SemiBold, fontSizePx_);
            const float labelW = static_cast<float>(text.measureWidth(FontRole::SemiBold, fontSizePx_, label_));
            const float textY = bounds_.y + (bounds_.h - static_cast<float>(fm.height)) * 0.5f;
            text.drawText(renderer, FontRole::SemiBold, fontSizePx_, label_,
                          bounds_.x + (bounds_.w - labelW) * 0.5f, textY, fg);
            break;
        }
    }
}

} // namespace notepad
