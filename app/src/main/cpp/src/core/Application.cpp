#include "core/Application.hpp"

#include "core/Logger.hpp"
#include "editor/Utf8.hpp"
#include "platform/PlatformBridge.hpp"

#include <algorithm>
#include <cmath>

namespace notepad {

Application::~Application() {
    shutdown();
}

bool Application::init() {
    const uint64_t startupStartUs = PerformanceMetrics::nowUs();

    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        Logger::error("Application", std::string("SDL_Init failed: ") + SDL_GetError());
        return false;
    }

    wakeEventType_ = SDL_RegisterEvents(1);
    if (wakeEventType_ != static_cast<uint32_t>(-1)) {
        PlatformBridge::instance().setWakeEventType(wakeEventType_);
    } else {
        wakeEventType_ = 0;
    }

    const Uint32 winFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_SHOWN;
    window_ = SDL_CreateWindow("C++ Notepad",
                               SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                               1080, 1920, winFlags);
    if (!window_) {
        Logger::error("Application", std::string("SDL_CreateWindow failed: ") + SDL_GetError());
        SDL_Quit();
        return false;
    }

    if (!renderer_.init(window_)) {
        shutdown();
        return false;
    }

    if (!textRenderer_.init()) {
        Logger::error("Application", "Failed to initialize TextRenderer");
        shutdown();
        return false;
    }

    metrics_.setRendererInfo(renderer_.backendName(),
                             renderer_.isAccelerated(),
                             renderer_.isVsyncEnabled());

    // Initialize persistence in app-private storage
    const std::string storageDir = PlatformBridge::instance().getStorageDir();
    FileStorage storage(storageDir);
    const bool isFirstRun = !FileStorage::fileExists(storage.indexFilePath()) &&
                            !FileStorage::fileExists(storage.stateFilePath());

    noteManager_ = std::make_unique<NoteManager>(std::move(storage));
    noteManager_->initialize();

    if (isFirstRun) {
        seedFirstRunWelcomeNote();
    } else {
        noteManager_->restoreLastDocument(document_);
        theme_.setMode(noteManager_->state().themeMode);
        editor_.setScrollY(noteManager_->state().scrollY);
    }

    density_ = PlatformBridge::instance().getDisplayDensity();
    insets_ = PlatformBridge::instance().latestInsets();
    PlatformBridge::instance().setSystemBarAppearance(theme_.isDark());

    renderer_.queryOutputSize(windowW_, windowH_);
    input_.setWindowSize(windowW_, windowH_);
    editor_.setFontSizePx(static_cast<int>(std::round(16.0f * density_)));
    editor_.setFocused(true, Document::currentTimestampMs());

    wireUIActions();
    updateLayout();
    pushImeSnapshotIfDirty();

    const uint64_t nowUs = PerformanceMetrics::nowUs();
    const double startupMs = static_cast<double>(nowUs - startupStartUs) / 1000.0;
    metrics_.markStartupComplete(startupMs);
    metrics_.refreshMemoryUsage();
    lastMemorySampleMs_ = Document::currentTimestampMs();
    lastFrameStartMs_ = lastMemorySampleMs_;

    Logger::info("Application", "Startup completed in " + std::to_string(startupMs) + " ms");

    initialized_ = true;
    running_ = true;
    needsRedraw_ = true;
    return true;
}

void Application::seedFirstRunWelcomeNote() {
    document_.loadContent(
        "Welcome to C++ Notepad\n"
        "\n"
        "Every pixel in this editor is rendered directly in C++17 using SDL2, "
        "SDL_Renderer, and SDL_ttf with HarfBuzz text shaping.\n"
        "\n"
        "Tap anywhere to start writing, or open the menu in the top-right corner "
        "to switch themes, manage notes, or inspect the live performance HUD.",
        false);
    noteManager_->saveCurrentNote(document_);
    document_.setCaret(0, false, false);
}

void Application::shutdown() noexcept {
    if (noteManager_) {
        noteManager_->saveSessionState(document_, theme_.mode(), editor_.scrollY());
        noteManager_.reset();
    }
    iconRenderer_.clearCache();
    textRenderer_.shutdown();
    renderer_.shutdown();
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (initialized_) {
        SDL_Quit();
        initialized_ = false;
    }
    running_ = false;
}

void Application::wireUIActions() {
    UIActions actions;
    actions.onNewNote = [this]() { handleActionNewNote(); };
    actions.onSaveNote = [this]() { handleActionSaveNote(); };
    actions.onOpenNote = [this](const std::string& id) { handleActionOpenNote(id); };
    actions.onDeleteNoteConfirmed = [this](const std::string& id) { handleActionDeleteConfirmed(id); };
    actions.onUndo = [this]() {
        if (document_.undo()) {
            editor_.resetBlink(Document::currentTimestampMs());
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
        }
    };
    actions.onRedo = [this]() {
        if (document_.redo()) {
            editor_.resetBlink(Document::currentTimestampMs());
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
        }
    };
    actions.onSelectAll = [this]() {
        document_.selectAll();
        markDirty();
    };
    actions.onCut = [this]() { handleActionCut(); };
    actions.onCopy = [this]() { handleActionCopy(); };
    actions.onPaste = [this]() { handleActionPaste(); };
    actions.onToggleTheme = [this]() { handleActionToggleTheme(); };
    actions.onToggleDiagnostics = [this]() {
        showDiagnostics_ = !showDiagnostics_;
        markDirty();
    };
    actions.onDismissKeyboard = []() {
        PlatformBridge::instance().hideSoftKeyboard();
    };
    actions.onDiscardAndContinue = [this](PendingUnsavedAction act, const std::string& targetId) {
        if (act == PendingUnsavedAction::NewNote) {
            noteManager_->newNote(document_);
            editor_.setScrollY(0.0f);
            editor_.resetBlink(Document::currentTimestampMs());
            ui_.showToast("New note", Document::currentTimestampMs());
        } else if (act == PendingUnsavedAction::OpenNote && !targetId.empty()) {
            noteManager_->openNote(targetId, document_);
            editor_.setScrollY(0.0f);
            editor_.resetBlink(Document::currentTimestampMs());
        }
        markDirty();
    };
    actions.onSaveAndContinue = [this](PendingUnsavedAction act, const std::string& targetId) {
        noteManager_->saveCurrentNote(document_);
        if (act == PendingUnsavedAction::NewNote) {
            noteManager_->newNote(document_);
            editor_.setScrollY(0.0f);
            ui_.showToast("Saved · New note", Document::currentTimestampMs());
        } else if (act == PendingUnsavedAction::OpenNote && !targetId.empty()) {
            noteManager_->openNote(targetId, document_);
            editor_.setScrollY(0.0f);
            ui_.showToast("Saved", Document::currentTimestampMs());
        }
        editor_.resetBlink(Document::currentTimestampMs());
        markDirty();
    };
    ui_.setActions(std::move(actions));
}

void Application::updateLayout() {
    renderer_.queryOutputSize(windowW_, windowH_);
    if (windowW_ <= 0 || windowH_ <= 0) {
        return;
    }
    input_.setWindowSize(windowW_, windowH_);
    const bool hasClip = PlatformBridge::instance().hasClipboardText();
    ui_.layout(windowW_, windowH_, density_, insets_, document_, *noteManager_,
               theme_.isDark(), showDiagnostics_, hasClip);

    const float padX = std::round(20.0f * density_);
    const float padY = std::round(18.0f * density_);
    editor_.setViewport(ui_.editorViewport(), density_, padX, padY);
    editor_.setFontSizePx(static_cast<int>(std::round(16.0f * density_)));
}

void Application::handleActionNewNote() {
    if (document_.isModified()) {
        ui_.openUnsavedConfirm(PendingUnsavedAction::NewNote);
        markDirty();
        return;
    }
    noteManager_->newNote(document_);
    editor_.setScrollY(0.0f);
    editor_.setFocused(true, Document::currentTimestampMs());
    ui_.showToast("New note", Document::currentTimestampMs());
    markDirty();
}

void Application::handleActionSaveNote() {
    if (noteManager_->saveCurrentNote(document_)) {
        ui_.showToast("Saved", Document::currentTimestampMs());
    } else {
        ui_.showToast("Save failed", Document::currentTimestampMs());
    }
    markDirty();
}

void Application::handleActionOpenNote(const std::string& noteId) {
    if (noteId == noteManager_->activeNoteId() && !document_.isModified()) {
        return;
    }
    if (document_.isModified()) {
        ui_.openUnsavedConfirm(PendingUnsavedAction::OpenNote, noteId);
        markDirty();
        return;
    }
    if (noteManager_->openNote(noteId, document_)) {
        editor_.setScrollY(0.0f);
        editor_.setFocused(true, Document::currentTimestampMs());
        markDirty();
    } else {
        ui_.showToast("Could not open note", Document::currentTimestampMs());
        markDirty();
    }
}

void Application::handleActionDeleteConfirmed(const std::string& noteId) {
    bool activeChanged = false;
    if (noteManager_->deleteNote(noteId, document_, activeChanged)) {
        if (activeChanged) {
            editor_.setScrollY(0.0f);
            editor_.resetBlink(Document::currentTimestampMs());
        }
        ui_.showToast("Note deleted", Document::currentTimestampMs());
    } else {
        ui_.showToast("Delete failed", Document::currentTimestampMs());
    }
    markDirty();
}

void Application::handleActionCopy() {
    if (!document_.hasSelection()) {
        return;
    }
    const std::string sel(document_.selectedText());
    if (PlatformBridge::instance().setClipboardText(sel)) {
        ui_.showToast("Copied", Document::currentTimestampMs());
    }
    markDirty();
}

void Application::handleActionCut() {
    if (!document_.hasSelection()) {
        return;
    }
    const std::string sel(document_.selectedText());
    if (PlatformBridge::instance().setClipboardText(sel)) {
        document_.deleteSelection();
        editor_.resetBlink(Document::currentTimestampMs());
        editor_.ensureCaretVisible(document_, textRenderer_);
        ui_.showToast("Cut", Document::currentTimestampMs());
    }
    markDirty();
}

void Application::handleActionPaste() {
    const std::string clip = PlatformBridge::instance().getClipboardText();
    if (clip.empty()) {
        ui_.showToast("Clipboard empty", Document::currentTimestampMs());
        markDirty();
        return;
    }
    document_.insertText(clip, true, false);
    editor_.resetBlink(Document::currentTimestampMs());
    editor_.ensureCaretVisible(document_, textRenderer_);
    ui_.showToast("Pasted", Document::currentTimestampMs());
    markDirty();
}

void Application::handleActionToggleTheme() {
    theme_.toggleMode();
    PlatformBridge::instance().setSystemBarAppearance(theme_.isDark());
    noteManager_->saveSessionState(document_, theme_.mode(), editor_.scrollY());
    markDirty();
}

void Application::handleBackNavigation() {
    if (ui_.overlay() != OverlayMode::None) {
        ui_.closeOverlay();
        markDirty();
        return;
    }
    if (insets_.imeBottom > 0.0f) {
        PlatformBridge::instance().hideSoftKeyboard();
        return;
    }
    noteManager_->saveSessionState(document_, theme_.mode(), editor_.scrollY());
    running_ = false;
}

void Application::drainPlatformCommands() {
    const auto commands = PlatformBridge::instance().drainCommands();
    if (commands.empty()) {
        return;
    }

    const uint64_t nowMs = Document::currentTimestampMs();
    for (const auto& cmd : commands) {
        if (cmd.timestampUs > 0) {
            metrics_.recordInputTimestampUs(cmd.timestampUs);
        }
        switch (cmd.type) {
            case ImeCommandType::CommitText:
                document_.commitComposingOrText(cmd.text, cmd.arg1);
                editor_.setFocused(true, nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                break;

            case ImeCommandType::SetComposingText:
                document_.setComposingText(cmd.text, cmd.arg1);
                editor_.setFocused(true, nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                break;

            case ImeCommandType::FinishComposingText:
                document_.finishComposingText();
                markDirty();
                break;

            case ImeCommandType::DeleteSurroundingUtf16:
                document_.deleteSurroundingUtf16(cmd.arg1, cmd.arg2);
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                break;

            case ImeCommandType::DeleteSurroundingCodepoints:
                document_.deleteSurroundingCodepoints(cmd.arg1, cmd.arg2);
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                break;

            case ImeCommandType::SetSelectionUtf16: {
                const size_t a = utf8::utf16ToByteOffset(document_.text(), static_cast<size_t>(std::max(0, cmd.arg1)));
                const size_t b = utf8::utf16ToByteOffset(document_.text(), static_cast<size_t>(std::max(0, cmd.arg2)));
                document_.setSelection(a, b, false);
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                break;
            }

            case ImeCommandType::UpdateInsets:
                if (cmd.insets != insets_) {
                    insets_ = cmd.insets;
                    updateLayout();
                    editor_.ensureCaretVisible(document_, textRenderer_);
                    markDirty();
                }
                break;

            case ImeCommandType::KeyAction:
                switch (cmd.keyAction) {
                    case ImeKeyAction::Backspace:
                        document_.deleteBackward();
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::ForwardDelete:
                        document_.deleteForward();
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::Enter:
                        document_.insertText("\n", true, false);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveLeft:
                        document_.moveCaretLeft(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveRight:
                        document_.moveCaretRight(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveUp:
                        editor_.moveCaretVertical(-1, cmd.flag, document_, textRenderer_);
                        editor_.resetBlink(nowMs);
                        break;
                    case ImeKeyAction::MoveDown:
                        editor_.moveCaretVertical(1, cmd.flag, document_, textRenderer_);
                        editor_.resetBlink(nowMs);
                        break;
                    case ImeKeyAction::MoveLineStart:
                        document_.moveCaretLineStart(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveLineEnd:
                        document_.moveCaretLineEnd(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveWordLeft:
                        document_.moveCaretWordLeft(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::MoveWordRight:
                        document_.moveCaretWordRight(cmd.flag);
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::SelectAll:
                        document_.selectAll();
                        break;
                    case ImeKeyAction::Copy:
                        handleActionCopy();
                        break;
                    case ImeKeyAction::Cut:
                        handleActionCut();
                        break;
                    case ImeKeyAction::Paste:
                        handleActionPaste();
                        break;
                    case ImeKeyAction::Undo:
                        document_.undo();
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::Redo:
                        document_.redo();
                        editor_.resetBlink(nowMs);
                        editor_.ensureCaretVisible(document_, textRenderer_);
                        break;
                    case ImeKeyAction::BackPressed:
                        handleBackNavigation();
                        break;
                }
                markDirty();
                break;
        }
    }
}

void Application::handlePointer(const PointerEvent& ev) {
    const uint64_t nowMs = Document::currentTimestampMs();
    metrics_.recordInputTimestampUs(PerformanceMetrics::nowUs());

    if (ev.phase == PointerPhase::Down) {
        if (ui_.handlePointerDown(ev.x, ev.y, document_, *noteManager_)) {
            editorPointerDown_ = false;
            markDirty();
            return;
        }

        // Check if dragging a selection handle first
        if (ui_.isEditorHit(ev.x, ev.y)) {
            const auto handle = editor_.hitTestHandle(ev.x, ev.y, document_, textRenderer_);
            if (handle != TextEditor::DragHandle::None) {
                editor_.startHandleDrag(handle, document_);
                editor_.stopScrollInertia();
                editorPointerDown_ = false;
                markDirty();
                return;
            }
            editorPointerDown_ = true;
            editorScrolling_ = false;
            editorDownX_ = ev.x;
            editorDownY_ = ev.y;
            editorLastScrollY_ = ev.y;
            editorDownTapCount_ = ev.tapCount;
            editor_.stopScrollInertia();
            markDirty();
        }
        return;
    }

    if (ev.phase == PointerPhase::Move) {
        if (ui_.handlePointerMove(ev.x, ev.y)) {
            markDirty();
            return;
        }
        if (editor_.isDraggingHandle()) {
            editor_.updateHandleDrag(ev.x, ev.y, document_, textRenderer_);
            markDirty();
            return;
        }
        if (editorPointerDown_) {
            const float dist = std::hypot(ev.x - editorDownX_, ev.y - editorDownY_);
            if (!editorScrolling_ && dist > 9.0f * density_) {
                editorScrolling_ = true;
            }
            if (editorScrolling_) {
                editor_.scrollBy(editorLastScrollY_ - ev.y);
                editorLastScrollY_ = ev.y;
                markDirty();
            }
        }
        return;
    }

    if (ev.phase == PointerPhase::Up) {
        if (ui_.handlePointerUp(ev.x, ev.y)) {
            editorPointerDown_ = false;
            markDirty();
            return;
        }
        if (editor_.isDraggingHandle()) {
            editor_.endHandleDrag();
            markDirty();
            return;
        }
        if (editorPointerDown_) {
            editorPointerDown_ = false;
            if (editorScrolling_) {
                editor_.addScrollVelocity(input_.lastVelocityY());
                editorScrolling_ = false;
            } else {
                editor_.setFocused(true, nowMs);
                if (editorDownTapCount_ == 2) {
                    editor_.selectWordAt(ev.x, ev.y, document_, textRenderer_);
                } else if (editorDownTapCount_ == 3) {
                    editor_.selectLineAt(ev.x, ev.y, document_, textRenderer_);
                } else {
                    const size_t offset = editor_.offsetAtPoint(ev.x, ev.y, document_, textRenderer_);
                    document_.setCaret(offset, false);
                    PlatformBridge::instance().showSoftKeyboard();
                }
                editor_.ensureCaretVisible(document_, textRenderer_);
            }
            markDirty();
        }
    }
}

void Application::handleKeyboard(const SDL_KeyboardEvent& key) {
    if (key.type != SDL_KEYDOWN) {
        return;
    }
    const uint64_t nowMs = Document::currentTimestampMs();
    metrics_.recordInputTimestampUs(PerformanceMetrics::nowUs());

    const bool ctrl = (key.keysym.mod & (KMOD_CTRL | KMOD_GUI)) != 0;
    const bool shift = (key.keysym.mod & KMOD_SHIFT) != 0;

    if (key.keysym.sym == SDLK_AC_BACK || key.keysym.sym == SDLK_ESCAPE) {
        handleBackNavigation();
        return;
    }

    if (ui_.overlay() != OverlayMode::None) {
        return;
    }

    if (ctrl) {
        switch (key.keysym.sym) {
            case SDLK_a: document_.selectAll(); markDirty(); return;
            case SDLK_c: handleActionCopy(); return;
            case SDLK_x: handleActionCut(); return;
            case SDLK_v: handleActionPaste(); return;
            case SDLK_s: handleActionSaveNote(); return;
            case SDLK_n: handleActionNewNote(); return;
            case SDLK_z:
                if (shift) document_.redo(); else document_.undo();
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                return;
            case SDLK_y:
                document_.redo();
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
                return;
            default:
                break;
        }
    }

    switch (key.keysym.sym) {
        case SDLK_BACKSPACE:
            if (ctrl) document_.deleteBackwardWord(); else document_.deleteBackward();
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_DELETE:
            document_.deleteForward();
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            document_.insertText("\n", true, false);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_TAB:
            document_.insertText("    ", true, false);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_LEFT:
            if (ctrl) document_.moveCaretWordLeft(shift); else document_.moveCaretLeft(shift);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_RIGHT:
            if (ctrl) document_.moveCaretWordRight(shift); else document_.moveCaretRight(shift);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_UP:
            editor_.moveCaretVertical(-1, shift, document_, textRenderer_);
            editor_.resetBlink(nowMs);
            markDirty();
            break;
        case SDLK_DOWN:
            editor_.moveCaretVertical(1, shift, document_, textRenderer_);
            editor_.resetBlink(nowMs);
            markDirty();
            break;
        case SDLK_HOME:
            document_.moveCaretLineStart(shift);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        case SDLK_END:
            document_.moveCaretLineEnd(shift);
            editor_.resetBlink(nowMs);
            editor_.ensureCaretVisible(document_, textRenderer_);
            markDirty();
            break;
        default:
            break;
    }
}

void Application::processEvent(const SDL_Event& event) {
    const uint64_t nowMs = Document::currentTimestampMs();

    if (event.type == wakeEventType_ && wakeEventType_ != 0) {
        drainPlatformCommands();
        return;
    }

    switch (event.type) {
        case SDL_QUIT:
        case SDL_APP_TERMINATING:
            if (noteManager_) {
                noteManager_->saveSessionState(document_, theme_.mode(), editor_.scrollY());
            }
            running_ = false;
            return;

        case SDL_APP_WILLENTERBACKGROUND:
            inBackground_ = true;
            if (noteManager_) {
                noteManager_->saveSessionState(document_, theme_.mode(), editor_.scrollY());
            }
            return;

        case SDL_APP_DIDENTERBACKGROUND:
            inBackground_ = true;
            return;

        case SDL_APP_WILLENTERFOREGROUND:
        case SDL_APP_DIDENTERFOREGROUND:
            inBackground_ = false;
            density_ = PlatformBridge::instance().getDisplayDensity();
            insets_ = PlatformBridge::instance().latestInsets();
            PlatformBridge::instance().setSystemBarAppearance(theme_.isDark());
            updateLayout();
            markDirty();
            return;

        case SDL_APP_LOWMEMORY:
            textRenderer_.trimTextureCache(32);
            Logger::warn("Application", "Low memory warning: trimmed text texture cache");
            return;

        case SDL_RENDER_TARGETS_RESET:
        case SDL_RENDER_DEVICE_RESET:
            Logger::info("Application", "Render context reset: rebuilding cached textures");
            textRenderer_.clearTextureCache();
            iconRenderer_.clearCache();
            markDirty();
            return;

        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                event.window.event == SDL_WINDOWEVENT_RESIZED) {
                density_ = PlatformBridge::instance().getDisplayDensity();
                updateLayout();
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
            } else if (event.window.event == SDL_WINDOWEVENT_EXPOSED) {
                markDirty();
            }
            return;

        case SDL_TEXTINPUT:
#if !defined(__ANDROID__)
            // On Android, text input arrives through our dedicated NotepadInputConnection bridge
            // to guarantee proper composing text, Unicode, and cursor handling.
            if (ui_.overlay() == OverlayMode::None) {
                metrics_.recordInputTimestampUs(PerformanceMetrics::nowUs());
                document_.insertText(event.text.text, true, true);
                editor_.resetBlink(nowMs);
                editor_.ensureCaretVisible(document_, textRenderer_);
                markDirty();
            }
#endif
            return;

        case SDL_KEYDOWN:
            handleKeyboard(event.key);
            return;

        case SDL_MOUSEWHEEL: {
            const float scrollPx = -static_cast<float>(event.wheel.y) * 56.0f * density_;
            if (!ui_.handleScroll(scrollPx)) {
                editor_.scrollBy(scrollPx);
            }
            markDirty();
            return;
        }

        default: {
            PointerEvent pe{};
            if (input_.translatePointer(event, pe, nowMs)) {
                handlePointer(pe);
            }
            break;
        }
    }
}

void Application::pushImeSnapshotIfDirty() {
    if (document_.version() == lastPushedDocVersion_) {
        return;
    }
    lastPushedDocVersion_ = document_.version();
    const std::string& text = document_.text();
    const int selStart = static_cast<int>(utf8::byteToUtf16Offset(text, document_.anchor()));
    const int selEnd = static_cast<int>(utf8::byteToUtf16Offset(text, document_.caret()));
    int compStart = -1;
    int compEnd = -1;
    if (document_.hasComposing()) {
        const TextRange comp = document_.composingRange();
        compStart = static_cast<int>(utf8::byteToUtf16Offset(text, comp.start));
        compEnd = static_cast<int>(utf8::byteToUtf16Offset(text, comp.end));
    }
    PlatformBridge::instance().pushImeSnapshot(text, selStart, selEnd, compStart, compEnd);
}

void Application::renderFrame(uint64_t frameStartUs) {
    updateLayout();
    ui_.render(renderer_, textRenderer_, iconRenderer_, editor_, document_, *noteManager_,
               theme_.colors(), metrics_, showDiagnostics_, insets_.imeBottom > 0.0f);

    const uint64_t frameEndUs = PerformanceMetrics::nowUs();
    const double frameMs = static_cast<double>(frameEndUs - frameStartUs) / 1000.0;
    metrics_.recordCacheStats(textRenderer_.cacheHits(),
                              textRenderer_.cacheMisses(),
                              textRenderer_.cacheEntries());
    metrics_.recordFrame(frameMs, frameEndUs, renderer_.drawCallCount());

    const uint64_t nowMs = Document::currentTimestampMs();
    if (nowMs - lastMemorySampleMs_ >= 1000) {
        metrics_.refreshMemoryUsage();
        lastMemorySampleMs_ = nowMs;
    }
    needsRedraw_ = false;
}

uint32_t Application::computeWaitTimeoutMs(uint64_t nowMs) const noexcept {
    if (inBackground_) {
        return 500;
    }
    if (needsRedraw_ || editor_.isAnimating()) {
        return 1; // Advance animation at VSync rate without busy-spinning
    }
    uint32_t timeout = 1000;
    const uint32_t blinkMs = editor_.nextBlinkDelayMs(nowMs);
    if (blinkMs > 0 && ui_.overlay() == OverlayMode::None && !document_.hasSelection()) {
        timeout = std::min(timeout, blinkMs);
    }
    const uint32_t toastMs = ui_.nextTimerMs(nowMs);
    if (toastMs > 0) {
        timeout = std::min(timeout, toastMs);
    }
    return std::max<uint32_t>(1, timeout);
}

int Application::run() {
    while (running_) {
        const uint64_t nowMs = Document::currentTimestampMs();
        const uint32_t waitMs = computeWaitTimeoutMs(nowMs);

        SDL_Event event{};
        if (SDL_WaitEventTimeout(&event, static_cast<int>(waitMs))) {
            processEvent(event);
            // Drain all queued events in the same frame for minimal input-to-render latency.
            while (running_ && SDL_PollEvent(&event)) {
                processEvent(event);
            }
        }
        drainPlatformCommands();
        pushImeSnapshotIfDirty();

        if (!running_) {
            break;
        }

        const uint64_t afterEventsMs = Document::currentTimestampMs();
        const float dtSec = std::clamp(
            static_cast<float>(afterEventsMs >= lastFrameStartMs_ ? (afterEventsMs - lastFrameStartMs_) : 16) / 1000.0f,
            0.001f, 0.1f);

        if (!inBackground_) {
            if (ui_.overlay() == OverlayMode::None && editor_.update(dtSec, afterEventsMs, document_, textRenderer_)) {
                needsRedraw_ = true;
            }
            if (ui_.update(afterEventsMs)) {
                needsRedraw_ = true;
            }
            if (needsRedraw_) {
                lastFrameStartMs_ = afterEventsMs;
                renderFrame(PerformanceMetrics::nowUs());
            } else {
                lastFrameStartMs_ = afterEventsMs;
            }
        }
    }
    return 0;
}

} // namespace notepad
