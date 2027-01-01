#pragma once

#include "core/Types.hpp"

namespace notepad {

enum class ThemeMode {
    Light,
    Dark
};

struct ThemeColors {
    ThemeMode mode{ThemeMode::Light};

    // Core specification colors
    Color background;
    Color editorSurface;
    Color primaryText;
    Color secondaryText;
    Color accent;
    Color divider;

    // Derived UI colors
    Color menuSurface;
    Color buttonHover;
    Color buttonPressed;
    Color selectionFill;
    Color accentSubtle;
    Color cursor;
    Color composingUnderline;
    Color scrollbarThumb;
    Color shadow;
    Color scrim;
    Color statusSaved;
    Color statusUnsaved;
    Color danger;
    Color dangerPressed;
    Color dangerSubtle;
    Color onAccent;
    Color toastBackground;
    Color toastText;
    Color placeholderText;
};

class ThemeManager {
public:
    ThemeManager() noexcept;

    void setMode(ThemeMode mode) noexcept;
    void toggleMode() noexcept;

    ThemeMode mode() const noexcept { return mode_; }
    bool isDark() const noexcept { return mode_ == ThemeMode::Dark; }
    const ThemeColors& colors() const noexcept { return colors_; }

    static ThemeColors makeLight() noexcept;
    static ThemeColors makeDark() noexcept;

private:
    ThemeMode mode_{ThemeMode::Light};
    ThemeColors colors_{};
};

} // namespace notepad
