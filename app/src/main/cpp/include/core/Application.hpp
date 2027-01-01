#pragma once

#include "core/PerformanceMetrics.hpp"
#include "core/ThemeManager.hpp"
#include "core/Types.hpp"
#include "editor/Document.hpp"
#include "editor/TextEditor.hpp"
#include "graphics/IconRenderer.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/TextRenderer.hpp"
#include "platform/InputManager.hpp"
#include "storage/NoteManager.hpp"
#include "ui/UIManager.hpp"

#include <SDL.h>
#include <cstdint>
#include <memory>
#include <string>

namespace notepad {

class Application {
public:
    Application() = default;
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    bool init();
    int run();
    void shutdown() noexcept;

private:
    void wireUIActions();
    void seedFirstRunWelcomeNote();
    void updateLayout();
    void processEvent(const SDL_Event& event);
    void drainPlatformCommands();
    void handlePointer(const PointerEvent& ev);
    void handleKeyboard(const SDL_KeyboardEvent& key);
    void handleBackNavigation();
    void handleActionNewNote();
    void handleActionSaveNote();
    void handleActionOpenNote(const std::string& noteId);
    void handleActionDeleteConfirmed(const std::string& noteId);
    void handleActionCut();
    void handleActionCopy();
    void handleActionPaste();
    void handleActionToggleTheme();
    void pushImeSnapshotIfDirty();
    void markDirty() noexcept { needsRedraw_ = true; }
    void renderFrame(uint64_t frameStartUs);
    uint32_t computeWaitTimeoutMs(uint64_t nowMs) const noexcept;

    SDL_Window* window_{nullptr};
    bool initialized_{false};
    bool running_{false};
    bool inBackground_{false};
    bool needsRedraw_{true};
    bool showDiagnostics_{false};

    int windowW_{0};
    int windowH_{0};
    float density_{1.0f};
    Insets insets_{};
    uint32_t wakeEventType_{0};

    uint64_t lastFrameStartMs_{0};
    uint64_t lastMemorySampleMs_{0};
    uint64_t lastPushedDocVersion_{0};

    // Editor drag tracking
    bool editorPointerDown_{false};
    bool editorScrolling_{false};
    float editorDownX_{0.0f};
    float editorDownY_{0.0f};
    float editorLastScrollY_{0.0f};
    int editorDownTapCount_{1};

    Renderer renderer_;
    TextRenderer textRenderer_;
    IconRenderer iconRenderer_;
    ThemeManager theme_;
    PerformanceMetrics metrics_;
    Document document_;
    TextEditor editor_;
    std::unique_ptr<NoteManager> noteManager_;
    UIManager ui_;
    InputManager input_;
};

} // namespace notepad
