#pragma once

#include "core/PerformanceMetrics.hpp"
#include "core/ThemeManager.hpp"
#include "core/Types.hpp"
#include "editor/Document.hpp"
#include "editor/TextEditor.hpp"
#include "graphics/IconRenderer.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/TextRenderer.hpp"
#include "storage/NoteManager.hpp"
#include "ui/Button.hpp"

#include <functional>
#include <string>
#include <vector>

namespace notepad {

enum class OverlayMode {
    None,
    MoreMenu,
    NotesSheet,
    ConfirmDelete,
    ConfirmUnsaved
};

enum class PendingUnsavedAction {
    None,
    NewNote,
    OpenNote
};

struct UIActions {
    std::function<void()> onNewNote;
    std::function<void()> onSaveNote;
    std::function<void(const std::string& noteId)> onOpenNote;
    std::function<void(const std::string& noteId)> onDeleteNoteConfirmed;
    std::function<void()> onUndo;
    std::function<void()> onRedo;
    std::function<void()> onSelectAll;
    std::function<void()> onCut;
    std::function<void()> onCopy;
    std::function<void()> onPaste;
    std::function<void()> onToggleTheme;
    std::function<void()> onToggleDiagnostics;
    std::function<void()> onDismissKeyboard;
    std::function<void(PendingUnsavedAction action, const std::string& targetNoteId)> onDiscardAndContinue;
    std::function<void(PendingUnsavedAction action, const std::string& targetNoteId)> onSaveAndContinue;
};

class UIManager {
public:
    UIManager() = default;

    void setActions(UIActions actions);
    void layout(int screenW, int screenH, float density, const Insets& insets,
                const Document& doc, const NoteManager& notes, bool isDark,
                bool showDiagnostics, bool hasClipboard);

    OverlayMode overlay() const noexcept { return overlay_; }
    void setOverlay(OverlayMode mode);
    void toggleMoreMenu();
    void openNotesSheet();
    void openDeleteConfirm(std::string noteId, std::string noteTitle);
    void openUnsavedConfirm(PendingUnsavedAction action, std::string targetNoteId = "");
    void closeOverlay();

    bool blocksEditorInput() const noexcept { return overlay_ != OverlayMode::None; }
    bool isToolbarHit(float x, float y) const noexcept;
    bool isEditorHit(float x, float y) const noexcept;
    const RectF& editorViewport() const noexcept { return editorViewport_; }

    // Pointer interaction (returns true if UI consumed the event).
    bool handlePointerDown(float x, float y, const Document& doc, const NoteManager& notes);
    bool handlePointerMove(float x, float y);
    bool handlePointerUp(float x, float y);
    bool handleScroll(float deltaY);

    void showToast(std::string message, uint64_t nowMs);
    bool update(uint64_t nowMs) noexcept;
    uint32_t nextTimerMs(uint64_t nowMs) const noexcept;

    void render(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                TextEditor& editor, const Document& doc, const NoteManager& notes,
                const ThemeColors& theme, const PerformanceMetrics& metrics,
                bool showDiagnostics, bool imeVisible);

private:
    struct NoteRowHit {
        std::string noteId;
        std::string title;
        RectF rowRect;
        RectF deleteRect;
    };

    Button* findHitButton(float x, float y);
    void renderTopBar(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                      const Document& doc, const NoteManager& notes, const ThemeColors& theme);
    void renderBottomBar(Renderer& renderer, TextRenderer& text, const Document& doc,
                         const NoteManager& notes, const ThemeColors& theme);
    void renderSelectionToolbar(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                                const ThemeColors& theme);
    void renderMoreMenu(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                        const ThemeColors& theme);
    void renderNotesSheet(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                          const NoteManager& notes, const ThemeColors& theme);
    void renderConfirmDelete(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                             const ThemeColors& theme);
    void renderConfirmUnsaved(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                              const ThemeColors& theme);
    void renderToast(Renderer& renderer, TextRenderer& text, const ThemeColors& theme);
    void renderDiagnostics(Renderer& renderer, TextRenderer& text, const ThemeColors& theme,
                           const PerformanceMetrics& metrics);

    UIActions actions_;
    OverlayMode overlay_{OverlayMode::None};

    int screenW_{0};
    int screenH_{0};
    float density_{1.0f};
    Insets insets_{};

    RectF topBarRect_{};
    RectF editorCardRect_{};
    RectF editorViewport_{};
    RectF bottomBarRect_{};
    RectF titleTouchRect_{};
    RectF menuRect_{};
    RectF notesSheetRect_{};
    RectF notesListRect_{};
    RectF dialogRect_{};
    RectF selectionBarRect_{};

    float notesScrollY_{0.0f};
    float notesMaxScrollY_{0.0f};
    bool titlePressed_{false};

    // Toolbar buttons
    Button btnNew_;
    Button btnSave_;
    Button btnMore_;

    // Dropdown menu buttons
    Button btnMenuNotes_;
    Button btnMenuUndo_;
    Button btnMenuRedo_;
    Button btnMenuSelectAll_;
    Button btnMenuCut_;
    Button btnMenuCopy_;
    Button btnMenuPaste_;
    Button btnMenuTheme_;
    Button btnMenuDiagnostics_;
    Button btnMenuDelete_;

    // Selection floating bar buttons
    Button btnSelCut_;
    Button btnSelCopy_;
    Button btnSelPaste_;
    Button btnSelAll_;
    bool showSelectionBar_{false};

    // Notes sheet header buttons
    Button btnSheetNew_;
    Button btnSheetClose_;
    std::vector<NoteRowHit> noteRows_;
    int pressedNoteRow_{-1};
    int pressedNoteDelete_{-1};

    // Dialog buttons
    Button btnDialogCancel_;
    Button btnDialogConfirm_;
    Button btnDialogSecondary_;
    std::string pendingDeleteId_;
    std::string pendingDeleteTitle_;
    PendingUnsavedAction pendingUnsavedAction_{PendingUnsavedAction::None};
    std::string pendingOpenNoteId_;

    // Active pointer tracking
    Button* pressedButton_{nullptr};
    bool draggingNotesList_{false};
    float notesDragStartY_{0.0f};
    float notesDragStartScroll_{0.0f};
    bool notesDragMoved_{false};

    // Toast notification
    std::string toastMessage_;
    uint64_t toastExpireMs_{0};
    bool toastVisible_{false};
};

} // namespace notepad
