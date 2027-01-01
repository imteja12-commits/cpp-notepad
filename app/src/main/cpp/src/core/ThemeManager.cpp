#include "core/ThemeManager.hpp"

namespace notepad {

ThemeManager::ThemeManager() noexcept : mode_(ThemeMode::Light), colors_(makeLight()) {}

void ThemeManager::setMode(ThemeMode mode) noexcept {
    mode_ = mode;
    colors_ = (mode == ThemeMode::Dark) ? makeDark() : makeLight();
}

void ThemeManager::toggleMode() noexcept {
    setMode(mode_ == ThemeMode::Light ? ThemeMode::Dark : ThemeMode::Light);
}

ThemeColors ThemeManager::makeLight() noexcept {
    ThemeColors c{};
    c.mode               = ThemeMode::Light;
    c.background         = Color::fromHex(0xF5F6F8);
    c.editorSurface      = Color::fromHex(0xFFFFFF);
    c.primaryText        = Color::fromHex(0x202124);
    c.secondaryText      = Color::fromHex(0x737780);
    c.accent             = Color::fromHex(0x315EFB);
    c.divider            = Color::fromHex(0xE7E9EE);

    c.menuSurface        = Color::fromHex(0xFFFFFF);
    c.buttonHover        = Color::fromHex(0x202124, 14);
    c.buttonPressed      = Color::fromHex(0x202124, 24);
    c.selectionFill      = Color::fromHex(0x315EFB, 52);
    c.accentSubtle       = Color::fromHex(0x315EFB, 22);
    c.cursor             = Color::fromHex(0x315EFB);
    c.composingUnderline = Color::fromHex(0x315EFB, 180);
    c.scrollbarThumb     = Color::fromHex(0x737780, 90);
    c.shadow             = Color::fromHex(0x101828, 30);
    c.scrim              = Color::fromHex(0x101828, 88);
    c.statusSaved        = Color::fromHex(0x1E8E3E);
    c.statusUnsaved      = Color::fromHex(0xD97706);
    c.danger             = Color::fromHex(0xD93025);
    c.dangerPressed      = Color::fromHex(0xB3261E);
    c.dangerSubtle       = Color::fromHex(0xD93025, 24);
    c.onAccent           = Color::fromHex(0xFFFFFF);
    c.toastBackground    = Color::fromHex(0x202124, 240);
    c.toastText          = Color::fromHex(0xF5F6F8);
    c.placeholderText    = Color::fromHex(0x9AA0AC);
    return c;
}

ThemeColors ThemeManager::makeDark() noexcept {
    ThemeColors c{};
    c.mode               = ThemeMode::Dark;
    c.background         = Color::fromHex(0x111318);
    c.editorSurface      = Color::fromHex(0x191C23);
    c.primaryText        = Color::fromHex(0xF1F3F5);
    c.secondaryText      = Color::fromHex(0xA1A6B0);
    c.accent             = Color::fromHex(0x8AA4FF);
    c.divider            = Color::fromHex(0x30343D);

    c.menuSurface        = Color::fromHex(0x20242D);
    c.buttonHover        = Color::fromHex(0xF1F3F5, 18);
    c.buttonPressed      = Color::fromHex(0xF1F3F5, 32);
    c.selectionFill      = Color::fromHex(0x8AA4FF, 64);
    c.accentSubtle       = Color::fromHex(0x8AA4FF, 30);
    c.cursor             = Color::fromHex(0x8AA4FF);
    c.composingUnderline = Color::fromHex(0x8AA4FF, 190);
    c.scrollbarThumb     = Color::fromHex(0xA1A6B0, 96);
    c.shadow             = Color::fromHex(0x000000, 120);
    c.scrim              = Color::fromHex(0x000000, 145);
    c.statusSaved        = Color::fromHex(0x52C478);
    c.statusUnsaved      = Color::fromHex(0xF5A524);
    c.danger             = Color::fromHex(0xF28B82);
    c.dangerPressed      = Color::fromHex(0xEE675C);
    c.dangerSubtle       = Color::fromHex(0xF28B82, 32);
    c.onAccent           = Color::fromHex(0x111318);
    c.toastBackground    = Color::fromHex(0x2B303B, 246);
    c.toastText          = Color::fromHex(0xF1F3F5);
    c.placeholderText    = Color::fromHex(0x6C727F);
    return c;
}

} // namespace notepad
