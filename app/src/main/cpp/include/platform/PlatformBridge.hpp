#pragma once

#include "core/Types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace notepad {

enum class ImeCommandType {
    CommitText,
    SetComposingText,
    FinishComposingText,
    DeleteSurroundingUtf16,
    DeleteSurroundingCodepoints,
    SetSelectionUtf16,
    UpdateInsets,
    KeyAction
};

enum class ImeKeyAction {
    Backspace,
    ForwardDelete,
    Enter,
    MoveLeft,
    MoveRight,
    MoveUp,
    MoveDown,
    MoveLineStart,
    MoveLineEnd,
    MoveWordLeft,
    MoveWordRight,
    SelectAll,
    Copy,
    Cut,
    Paste,
    Undo,
    Redo,
    BackPressed
};

struct ImeCommand {
    ImeCommandType type{ImeCommandType::CommitText};
    std::string text;
    int arg1{0};
    int arg2{0};
    bool flag{false};
    Insets insets{};
    ImeKeyAction keyAction{ImeKeyAction::Backspace};
    uint64_t timestampUs{0};
};

// Bridges Android JNI (IME, WindowInsets, system bar theme, density, storage) to C++17 core.
// Thread-safe: commands queued from Android UI thread are drained on SDL render thread.
class PlatformBridge {
public:
    static PlatformBridge& instance() noexcept;

    void setWakeEventType(uint32_t eventType) noexcept;
    void enqueueCommand(ImeCommand cmd);
    std::vector<ImeCommand> drainCommands();

    // Platform queries
    std::string getStorageDir() const;
    float getDisplayDensity() const noexcept;
    bool hasClipboardText() const;
    std::string getClipboardText() const;
    bool setClipboardText(const std::string& text) const;

    // Platform commands
    void showSoftKeyboard() const;
    void hideSoftKeyboard() const;
    void setSystemBarAppearance(bool darkTheme) const;
    void pushImeSnapshot(const std::string& utf8Text,
                         int selStartUtf16, int selEndUtf16,
                         int compStartUtf16, int compEndUtf16) const;

    // Query latest insets directly
    void setInitialInsets(const Insets& insets) noexcept;
    Insets latestInsets() const noexcept;

    // Called from JNI on Android UI thread
    void updateInsetsFromPlatform(const Insets& insets);

private:
    PlatformBridge() = default;
    void notifyWakeEvent() const noexcept;
};

} // namespace notepad
