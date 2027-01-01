#include "ui/UIManager.hpp"

#include "editor/Utf8.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace notepad {

namespace {
constexpr uint64_t kToastDurationMs = 2100;
} // namespace

void UIManager::setActions(UIActions actions) {
    actions_ = std::move(actions);

    btnNew_.setStyle(ButtonStyle::GhostIcon);
    btnNew_.setIcon(IconId::Plus);
    btnNew_.setIconSize(22.0f);
    btnNew_.setOnClick([this]() {
        if (actions_.onNewNote) actions_.onNewNote();
    });

    btnSave_.setStyle(ButtonStyle::GhostIcon);
    btnSave_.setIcon(IconId::Save);
    btnSave_.setIconSize(21.0f);
    btnSave_.setOnClick([this]() {
        if (actions_.onSaveNote) actions_.onSaveNote();
    });

    btnMore_.setStyle(ButtonStyle::GhostIcon);
    btnMore_.setIcon(IconId::MoreVertical);
    btnMore_.setIconSize(22.0f);
    btnMore_.setOnClick([this]() { toggleMoreMenu(); });

    // Menu rows
    btnMenuNotes_.setStyle(ButtonStyle::MenuRow);
    btnMenuNotes_.setIcon(IconId::NotesList);
    btnMenuNotes_.setLabel("Saved notes");
    btnMenuNotes_.setOnClick([this]() { openNotesSheet(); });

    btnMenuUndo_.setStyle(ButtonStyle::MenuRow);
    btnMenuUndo_.setIcon(IconId::Undo);
    btnMenuUndo_.setLabel("Undo");
    btnMenuUndo_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onUndo) actions_.onUndo();
    });

    btnMenuRedo_.setStyle(ButtonStyle::MenuRow);
    btnMenuRedo_.setIcon(IconId::Redo);
    btnMenuRedo_.setLabel("Redo");
    btnMenuRedo_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onRedo) actions_.onRedo();
    });

    btnMenuSelectAll_.setStyle(ButtonStyle::MenuRow);
    btnMenuSelectAll_.setIcon(IconId::SelectAll);
    btnMenuSelectAll_.setLabel("Select all");
    btnMenuSelectAll_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onSelectAll) actions_.onSelectAll();
    });

    btnMenuCut_.setStyle(ButtonStyle::MenuRow);
    btnMenuCut_.setIcon(IconId::Cut);
    btnMenuCut_.setLabel("Cut");
    btnMenuCut_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onCut) actions_.onCut();
    });

    btnMenuCopy_.setStyle(ButtonStyle::MenuRow);
    btnMenuCopy_.setIcon(IconId::Copy);
    btnMenuCopy_.setLabel("Copy");
    btnMenuCopy_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onCopy) actions_.onCopy();
    });

    btnMenuPaste_.setStyle(ButtonStyle::MenuRow);
    btnMenuPaste_.setIcon(IconId::Paste);
    btnMenuPaste_.setLabel("Paste");
    btnMenuPaste_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onPaste) actions_.onPaste();
    });

    btnMenuTheme_.setStyle(ButtonStyle::MenuRow);
    btnMenuTheme_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onToggleTheme) actions_.onToggleTheme();
    });

    btnMenuDiagnostics_.setStyle(ButtonStyle::MenuRow);
    btnMenuDiagnostics_.setIcon(IconId::Activity);
    btnMenuDiagnostics_.setLabel("Performance HUD");
    btnMenuDiagnostics_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onToggleDiagnostics) actions_.onToggleDiagnostics();
    });

    btnMenuDelete_.setStyle(ButtonStyle::MenuRow);
    btnMenuDelete_.setIcon(IconId::Trash);
    btnMenuDelete_.setLabel("Delete note");
    btnMenuDelete_.setDestructive(true);
    btnMenuDelete_.setOnClick([this]() {
        // Handler is wired in layout based on active note ID.
    });

    // Selection floating toolbar
    btnSelCut_.setStyle(ButtonStyle::GhostText);
    btnSelCut_.setLabel("Cut");
    btnSelCut_.setCornerRadius(6.0f);
    btnSelCut_.setOnClick([this]() { if (actions_.onCut) actions_.onCut(); });

    btnSelCopy_.setStyle(ButtonStyle::GhostText);
    btnSelCopy_.setLabel("Copy");
    btnSelCopy_.setCornerRadius(6.0f);
    btnSelCopy_.setOnClick([this]() { if (actions_.onCopy) actions_.onCopy(); });

    btnSelPaste_.setStyle(ButtonStyle::GhostText);
    btnSelPaste_.setLabel("Paste");
    btnSelPaste_.setCornerRadius(6.0f);
    btnSelPaste_.setOnClick([this]() { if (actions_.onPaste) actions_.onPaste(); });

    btnSelAll_.setStyle(ButtonStyle::GhostText);
    btnSelAll_.setLabel("All");
    btnSelAll_.setCornerRadius(6.0f);
    btnSelAll_.setOnClick([this]() { if (actions_.onSelectAll) actions_.onSelectAll(); });

    // Notes sheet header
    btnSheetNew_.setStyle(ButtonStyle::FilledAccent);
    btnSheetNew_.setIcon(IconId::Plus);
    btnSheetNew_.setLabel("New");
    btnSheetNew_.setCornerRadius(8.0f);
    btnSheetNew_.setOnClick([this]() {
        closeOverlay();
        if (actions_.onNewNote) actions_.onNewNote();
    });

    btnSheetClose_.setStyle(ButtonStyle::GhostIcon);
    btnSheetClose_.setIcon(IconId::Close);
    btnSheetClose_.setIconSize(20.0f);
    btnSheetClose_.setOnClick([this]() { closeOverlay(); });

    // Dialog buttons
    btnDialogCancel_.setStyle(ButtonStyle::Tonal);
    btnDialogCancel_.setLabel("Cancel");
    btnDialogCancel_.setCornerRadius(8.0f);
    btnDialogCancel_.setOnClick([this]() { closeOverlay(); });
}

void UIManager::setOverlay(OverlayMode mode) {
    overlay_ = mode;
    pressedButton_ = nullptr;
    pressedNoteRow_ = -1;
    pressedNoteDelete_ = -1;
    draggingNotesList_ = false;
}

void UIManager::toggleMoreMenu() {
    setOverlay(overlay_ == OverlayMode::MoreMenu ? OverlayMode::None : OverlayMode::MoreMenu);
}

void UIManager::openNotesSheet() {
    notesScrollY_ = 0.0f;
    setOverlay(OverlayMode::NotesSheet);
}

void UIManager::openDeleteConfirm(std::string noteId, std::string noteTitle) {
    pendingDeleteId_ = std::move(noteId);
    pendingDeleteTitle_ = std::move(noteTitle);
    setOverlay(OverlayMode::ConfirmDelete);
}

void UIManager::openUnsavedConfirm(PendingUnsavedAction action, std::string targetNoteId) {
    pendingUnsavedAction_ = action;
    pendingOpenNoteId_ = std::move(targetNoteId);
    setOverlay(OverlayMode::ConfirmUnsaved);
}

void UIManager::closeOverlay() {
    setOverlay(OverlayMode::None);
}

void UIManager::layout(int screenW, int screenH, float density, const Insets& insets,
                       const Document& doc, const NoteManager& notes, bool isDark,
                       bool showDiagnostics, bool hasClipboard) {
    screenW_ = std::max(1, screenW);
    screenH_ = std::max(1, screenH);
    density_ = std::max(0.75f, density);
    insets_ = insets;

    const float d = density_;
    const float w = static_cast<float>(screenW_);
    const float h = static_cast<float>(screenH_);
    const float safeLeft = insets_.left;
    const float safeRight = insets_.right;
    const float safeTop = insets_.top;
    const float safeBottom = insets_.effectiveBottom();
    const float availW = std::max(100.0f, w - safeLeft - safeRight);

    // 8dp spacing grid
    const float topBarH = 56.0f * d;
    const float bottomBarH = 40.0f * d;
    const float btnSize = 48.0f * d; // Mandatory minimum 48dp touch target
    const float sidePad = 8.0f * d;

    topBarRect_ = RectF{safeLeft, safeTop, availW, topBarH};
    bottomBarRect_ = RectF{safeLeft, h - safeBottom - bottomBarH, availW, bottomBarH};

    // Place top toolbar icon buttons on the right
    const float btnY = topBarRect_.y + (topBarH - btnSize) * 0.5f;
    btnMore_.setBounds(RectF{topBarRect_.right() - sidePad - btnSize, btnY, btnSize, btnSize});
    btnSave_.setBounds(RectF{btnMore_.bounds().x - btnSize, btnY, btnSize, btnSize});
    btnNew_.setBounds(RectF{btnSave_.bounds().x - btnSize, btnY, btnSize, btnSize});

    btnSave_.setBadgeDot(doc.isModified());
    titleTouchRect_ = RectF{
        topBarRect_.x + 8.0f * d,
        topBarRect_.y + 4.0f * d,
        std::max(80.0f * d, btnNew_.bounds().x - topBarRect_.x - 16.0f * d),
        topBarH - 8.0f * d
    };

    // Writing canvas: full-width edge-to-edge on phones, softly centered sheet on wide tablets.
    const float editorTop = topBarRect_.bottom() + 1.0f;
    const float editorH = std::max(80.0f, bottomBarRect_.y - editorTop - 1.0f);
    const float maxSheetW = 820.0f * d;
    if (availW > maxSheetW + 48.0f * d) {
        const float sheetX = safeLeft + (availW - maxSheetW) * 0.5f;
        editorCardRect_ = RectF{sheetX, editorTop + 12.0f * d, maxSheetW, std::max(60.0f, editorH - 24.0f * d)};
    } else {
        editorCardRect_ = RectF{safeLeft, editorTop, availW, editorH};
    }
    editorViewport_ = editorCardRect_;

    // Dropdown menu geometry
    const float menuW = std::min(248.0f * d, availW - 24.0f * d);
    const float rowH = 48.0f * d;
    const float menuDivH = 9.0f * d;
    const float menuPadV = 8.0f * d;
    const float totalMenuH = menuPadV * 2.0f + rowH * 10.0f + menuDivH * 4.0f;
    const float menuX = std::max(safeLeft + 12.0f * d, btnMore_.bounds().right() - menuW);
    const float menuY = topBarRect_.bottom() - 2.0f * d;
    menuRect_ = RectF{menuX, menuY, menuW, std::min(totalMenuH, h - safeBottom - menuY - 12.0f * d)};

    const int menuFontPx = static_cast<int>(std::round(14.5f * d));
    float ry = menuRect_.y + menuPadV;
    auto placeRow = [&](Button& b) {
        b.setBounds(RectF{menuRect_.x, ry, menuW, rowH});
        b.setFontSize(menuFontPx);
        ry += rowH;
    };

    btnMenuNotes_.setTrailingLabel(std::to_string(notes.notes().size()));
    placeRow(btnMenuNotes_);
    ry += menuDivH;

    btnMenuUndo_.setEnabled(doc.canUndo());
    btnMenuRedo_.setEnabled(doc.canRedo());
    btnMenuSelectAll_.setEnabled(!doc.empty());
    placeRow(btnMenuUndo_);
    placeRow(btnMenuRedo_);
    placeRow(btnMenuSelectAll_);
    ry += menuDivH;

    btnMenuCut_.setEnabled(doc.hasSelection());
    btnMenuCopy_.setEnabled(doc.hasSelection());
    btnMenuPaste_.setEnabled(hasClipboard);
    placeRow(btnMenuCut_);
    placeRow(btnMenuCopy_);
    placeRow(btnMenuPaste_);
    ry += menuDivH;

    btnMenuTheme_.setIcon(isDark ? IconId::Sun : IconId::Moon);
    btnMenuTheme_.setLabel(isDark ? "Light theme" : "Dark theme");
    placeRow(btnMenuTheme_);

    btnMenuDiagnostics_.setTrailingLabel(showDiagnostics ? "On" : "Off");
    placeRow(btnMenuDiagnostics_);
    ry += menuDivH;

    const bool canDeleteCurrent = notes.activeNoteExistsOnDisk();
    btnMenuDelete_.setEnabled(canDeleteCurrent);
    if (canDeleteCurrent) {
        const std::string activeId = notes.activeNoteId();
        const std::string activeTitle = doc.derivedTitle();
        btnMenuDelete_.setOnClick([this, activeId, activeTitle]() {
            openDeleteConfirm(activeId, activeTitle);
        });
    } else {
        btnMenuDelete_.setOnClick(nullptr);
    }
    placeRow(btnMenuDelete_);

    // Floating selection toolbar (shown when text is selected & no modal overlay open)
    showSelectionBar_ = doc.hasSelection() && overlay_ == OverlayMode::None;
    const float selBarH = 44.0f * d;
    const float selBtnW = 64.0f * d;
    const float selBarW = selBtnW * 4.0f + 16.0f * d;
    const float selBarX = editorViewport_.x + (editorViewport_.w - selBarW) * 0.5f;
    const float selBarY = bottomBarRect_.y - selBarH - 12.0f * d;
    selectionBarRect_ = RectF{selBarX, selBarY, selBarW, selBarH};
    const int selFontPx = static_cast<int>(std::round(13.5f * d));
    float sx = selectionBarRect_.x + 8.0f * d;
    for (Button* b : {&btnSelCut_, &btnSelCopy_, &btnSelPaste_, &btnSelAll_}) {
        b->setBounds(RectF{sx, selectionBarRect_.y + 2.0f * d, selBtnW, selBarH - 4.0f * d});
        b->setFontSize(selFontPx);
        sx += selBtnW;
    }
    btnSelCut_.setEnabled(doc.hasSelection());
    btnSelCopy_.setEnabled(doc.hasSelection());
    btnSelPaste_.setEnabled(hasClipboard);
    btnSelAll_.setEnabled(!doc.empty());

    // Notes sheet geometry
    const float sheetW = std::min(520.0f * d, availW - 32.0f * d);
    const float sheetH = std::min(600.0f * d, (h - safeTop - safeBottom) - 48.0f * d);
    notesSheetRect_ = RectF{
        safeLeft + (availW - sheetW) * 0.5f,
        safeTop + (h - safeTop - safeBottom - sheetH) * 0.5f,
        sheetW, sheetH
    };
    const float sheetHeaderH = 60.0f * d;
    btnSheetClose_.setBounds(RectF{notesSheetRect_.right() - 8.0f * d - btnSize,
                                   notesSheetRect_.y + (sheetHeaderH - btnSize) * 0.5f,
                                   btnSize, btnSize});
    const float newBtnW = 84.0f * d;
    const float newBtnH = 38.0f * d;
    btnSheetNew_.setBounds(RectF{btnSheetClose_.bounds().x - 8.0f * d - newBtnW,
                                 notesSheetRect_.y + (sheetHeaderH - newBtnH) * 0.5f,
                                 newBtnW, newBtnH});
    btnSheetNew_.setFontSize(static_cast<int>(std::round(13.5f * d)));

    notesListRect_ = RectF{
        notesSheetRect_.x,
        notesSheetRect_.y + sheetHeaderH + 1.0f,
        notesSheetRect_.w,
        std::max(40.0f, notesSheetRect_.h - sheetHeaderH - 1.0f)
    };

    // Build note rows hit-test list
    noteRows_.clear();
    const float noteRowH = 74.0f * d;
    const auto& list = notes.notes();
    const float totalListH = static_cast<float>(list.size()) * noteRowH;
    notesMaxScrollY_ = std::max(0.0f, totalListH - notesListRect_.h);
    notesScrollY_ = std::clamp(notesScrollY_, 0.0f, notesMaxScrollY_);

    float ny = notesListRect_.y - notesScrollY_;
    for (const auto& meta : list) {
        RectF row{notesListRect_.x, ny, notesListRect_.w, noteRowH};
        RectF del{row.right() - 8.0f * d - btnSize, row.y + (noteRowH - btnSize) * 0.5f, btnSize, btnSize};
        noteRows_.push_back(NoteRowHit{meta.id, meta.title, row, del});
        ny += noteRowH;
    }

    // Confirmation dialog geometry
    const float dlgW = std::min(340.0f * d, availW - 40.0f * d);
    const float dlgH = 184.0f * d;
    dialogRect_ = RectF{
        safeLeft + (availW - dlgW) * 0.5f,
        safeTop + (h - safeTop - safeBottom - dlgH) * 0.5f,
        dlgW, dlgH
    };
    const float dlgPad = 20.0f * d;
    const float dlgBtnH = 44.0f * d;
    const float dlgBtnY = dialogRect_.bottom() - dlgPad - dlgBtnH;
    const int dlgFontPx = static_cast<int>(std::round(14.0f * d));

    if (overlay_ == OverlayMode::ConfirmDelete) {
        const float bw = (dlgW - dlgPad * 2.0f - 10.0f * d) * 0.5f;
        btnDialogCancel_.setBounds(RectF{dialogRect_.x + dlgPad, dlgBtnY, bw, dlgBtnH});
        btnDialogCancel_.setFontSize(dlgFontPx);
        btnDialogCancel_.setLabel("Cancel");
        btnDialogCancel_.setStyle(ButtonStyle::Tonal);
        btnDialogCancel_.setOnClick([this]() { closeOverlay(); });

        btnDialogConfirm_.setBounds(RectF{btnDialogCancel_.bounds().right() + 10.0f * d, dlgBtnY, bw, dlgBtnH});
        btnDialogConfirm_.setFontSize(dlgFontPx);
        btnDialogConfirm_.setLabel("Delete");
        btnDialogConfirm_.setStyle(ButtonStyle::FilledDanger);
        btnDialogConfirm_.setOnClick([this]() {
            const std::string target = pendingDeleteId_;
            closeOverlay();
            if (actions_.onDeleteNoteConfirmed && !target.empty()) {
                actions_.onDeleteNoteConfirmed(target);
            }
        });
    } else if (overlay_ == OverlayMode::ConfirmUnsaved) {
        const float gap = 8.0f * d;
        const float bw = (dlgW - dlgPad * 2.0f - gap * 2.0f) / 3.0f;
        btnDialogCancel_.setBounds(RectF{dialogRect_.x + dlgPad, dlgBtnY, bw, dlgBtnH});
        btnDialogCancel_.setFontSize(dlgFontPx);
        btnDialogCancel_.setLabel("Cancel");
        btnDialogCancel_.setStyle(ButtonStyle::Tonal);
        btnDialogCancel_.setOnClick([this]() { closeOverlay(); });

        btnDialogSecondary_.setBounds(RectF{btnDialogCancel_.bounds().right() + gap, dlgBtnY, bw, dlgBtnH});
        btnDialogSecondary_.setFontSize(dlgFontPx);
        btnDialogSecondary_.setLabel("Discard");
        btnDialogSecondary_.setStyle(ButtonStyle::Tonal);
        btnDialogSecondary_.setDestructive(true);
        btnDialogSecondary_.setOnClick([this]() {
            const auto act = pendingUnsavedAction_;
            const std::string target = pendingOpenNoteId_;
            closeOverlay();
            if (actions_.onDiscardAndContinue) {
                actions_.onDiscardAndContinue(act, target);
            }
        });

        btnDialogConfirm_.setBounds(RectF{btnDialogSecondary_.bounds().right() + gap, dlgBtnY, bw, dlgBtnH});
        btnDialogConfirm_.setFontSize(dlgFontPx);
        btnDialogConfirm_.setLabel("Save");
        btnDialogConfirm_.setStyle(ButtonStyle::FilledAccent);
        btnDialogConfirm_.setOnClick([this]() {
            const auto act = pendingUnsavedAction_;
            const std::string target = pendingOpenNoteId_;
            closeOverlay();
            if (actions_.onSaveAndContinue) {
                actions_.onSaveAndContinue(act, target);
            }
        });
    }
}

bool UIManager::isToolbarHit(float x, float y) const noexcept {
    return topBarRect_.contains(x, y) || bottomBarRect_.contains(x, y) ||
           (showSelectionBar_ && selectionBarRect_.contains(x, y));
}

bool UIManager::isEditorHit(float x, float y) const noexcept {
    return overlay_ == OverlayMode::None &&
           editorViewport_.contains(x, y) &&
           !(showSelectionBar_ && selectionBarRect_.contains(x, y));
}

Button* UIManager::findHitButton(float x, float y) {
    if (overlay_ == OverlayMode::MoreMenu) {
        for (Button* b : {&btnMenuNotes_, &btnMenuUndo_, &btnMenuRedo_, &btnMenuSelectAll_,
                          &btnMenuCut_, &btnMenuCopy_, &btnMenuPaste_, &btnMenuTheme_,
                          &btnMenuDiagnostics_, &btnMenuDelete_}) {
            if (b->hitTest(x, y)) return b;
        }
        return nullptr;
    }
    if (overlay_ == OverlayMode::NotesSheet) {
        if (btnSheetNew_.hitTest(x, y)) return &btnSheetNew_;
        if (btnSheetClose_.hitTest(x, y)) return &btnSheetClose_;
        return nullptr;
    }
    if (overlay_ == OverlayMode::ConfirmDelete) {
        if (btnDialogCancel_.hitTest(x, y)) return &btnDialogCancel_;
        if (btnDialogConfirm_.hitTest(x, y)) return &btnDialogConfirm_;
        return nullptr;
    }
    if (overlay_ == OverlayMode::ConfirmUnsaved) {
        if (btnDialogCancel_.hitTest(x, y)) return &btnDialogCancel_;
        if (btnDialogSecondary_.hitTest(x, y)) return &btnDialogSecondary_;
        if (btnDialogConfirm_.hitTest(x, y)) return &btnDialogConfirm_;
        return nullptr;
    }
    if (showSelectionBar_) {
        for (Button* b : {&btnSelCut_, &btnSelCopy_, &btnSelPaste_, &btnSelAll_}) {
            if (b->hitTest(x, y)) return b;
        }
    }
    for (Button* b : {&btnNew_, &btnSave_, &btnMore_}) {
        if (b->hitTest(x, y)) return b;
    }
    return nullptr;
}

bool UIManager::handlePointerDown(float x, float y, const Document&, const NoteManager&) {
    pressedButton_ = nullptr;
    pressedNoteRow_ = -1;
    pressedNoteDelete_ = -1;
    titlePressed_ = false;
    draggingNotesList_ = false;

    if (overlay_ == OverlayMode::MoreMenu) {
        if (Button* b = findHitButton(x, y)) {
            pressedButton_ = b;
            b->setPressed(true);
            return true;
        }
        // Tapping outside dismisses menu
        if (!menuRect_.contains(x, y)) {
            closeOverlay();
        }
        return true;
    }

    if (overlay_ == OverlayMode::NotesSheet) {
        if (Button* b = findHitButton(x, y)) {
            pressedButton_ = b;
            b->setPressed(true);
            return true;
        }
        if (notesListRect_.contains(x, y)) {
            draggingNotesList_ = true;
            notesDragStartY_ = y;
            notesDragStartScroll_ = notesScrollY_;
            notesDragMoved_ = false;
            for (size_t i = 0; i < noteRows_.size(); ++i) {
                if (noteRows_[i].deleteRect.contains(x, y)) {
                    pressedNoteDelete_ = static_cast<int>(i);
                    break;
                }
                if (noteRows_[i].rowRect.contains(x, y)) {
                    pressedNoteRow_ = static_cast<int>(i);
                    break;
                }
            }
            return true;
        }
        if (!notesSheetRect_.contains(x, y)) {
            closeOverlay();
        }
        return true;
    }

    if (overlay_ == OverlayMode::ConfirmDelete || overlay_ == OverlayMode::ConfirmUnsaved) {
        if (Button* b = findHitButton(x, y)) {
            pressedButton_ = b;
            b->setPressed(true);
            return true;
        }
        if (!dialogRect_.contains(x, y)) {
            closeOverlay();
        }
        return true;
    }

    // No overlay open
    if (Button* b = findHitButton(x, y)) {
        pressedButton_ = b;
        b->setPressed(true);
        return true;
    }
    if (titleTouchRect_.contains(x, y)) {
        titlePressed_ = true;
        return true;
    }
    if (topBarRect_.contains(x, y) || bottomBarRect_.contains(x, y) ||
        (showSelectionBar_ && selectionBarRect_.contains(x, y))) {
        return true;
    }
    return false;
}

bool UIManager::handlePointerMove(float x, float y) {
    if (pressedButton_) {
        pressedButton_->setPressed(pressedButton_->hitTest(x, y));
        return true;
    }
    if (titlePressed_) {
        titlePressed_ = titleTouchRect_.contains(x, y);
        return true;
    }
    if (draggingNotesList_) {
        const float dy = y - notesDragStartY_;
        if (std::fabs(dy) > 8.0f * density_) {
            notesDragMoved_ = true;
            pressedNoteRow_ = -1;
            pressedNoteDelete_ = -1;
        }
        notesScrollY_ = std::clamp(notesDragStartScroll_ - dy, 0.0f, notesMaxScrollY_);
        return true;
    }
    return overlay_ != OverlayMode::None;
}

bool UIManager::handlePointerUp(float x, float y) {
    if (pressedButton_) {
        Button* b = pressedButton_;
        const bool fire = b->hitTest(x, y);
        b->setPressed(false);
        pressedButton_ = nullptr;
        if (fire) {
            b->trigger();
        }
        return true;
    }
    if (titlePressed_) {
        titlePressed_ = false;
        if (titleTouchRect_.contains(x, y)) {
            openNotesSheet();
        }
        return true;
    }
    if (draggingNotesList_) {
        draggingNotesList_ = false;
        if (!notesDragMoved_) {
            if (pressedNoteDelete_ >= 0 && pressedNoteDelete_ < static_cast<int>(noteRows_.size())) {
                const auto& r = noteRows_[static_cast<size_t>(pressedNoteDelete_)];
                if (r.deleteRect.contains(x, y)) {
                    openDeleteConfirm(r.noteId, r.title);
                }
            } else if (pressedNoteRow_ >= 0 && pressedNoteRow_ < static_cast<int>(noteRows_.size())) {
                const auto& r = noteRows_[static_cast<size_t>(pressedNoteRow_)];
                if (r.rowRect.contains(x, y)) {
                    const std::string id = r.noteId;
                    closeOverlay();
                    if (actions_.onOpenNote) {
                        actions_.onOpenNote(id);
                    }
                }
            }
        }
        pressedNoteRow_ = -1;
        pressedNoteDelete_ = -1;
        return true;
    }
    return overlay_ != OverlayMode::None;
}

bool UIManager::handleScroll(float deltaY) {
    if (overlay_ == OverlayMode::NotesSheet) {
        notesScrollY_ = std::clamp(notesScrollY_ + deltaY, 0.0f, notesMaxScrollY_);
        return true;
    }
    return overlay_ != OverlayMode::None;
}

void UIManager::showToast(std::string message, uint64_t nowMs) {
    toastMessage_ = std::move(message);
    toastExpireMs_ = nowMs + kToastDurationMs;
    toastVisible_ = true;
}

bool UIManager::update(uint64_t nowMs) noexcept {
    if (toastVisible_ && nowMs >= toastExpireMs_) {
        toastVisible_ = false;
        return true;
    }
    return false;
}

uint32_t UIManager::nextTimerMs(uint64_t nowMs) const noexcept {
    if (!toastVisible_) {
        return 0;
    }
    if (nowMs >= toastExpireMs_) {
        return 1;
    }
    return static_cast<uint32_t>(toastExpireMs_ - nowMs);
}

void UIManager::render(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                       TextEditor& editor, const Document& doc, const NoteManager& notes,
                       const ThemeColors& theme, const PerformanceMetrics& metrics,
                       bool showDiagnostics, bool) {
    // 1. Base window background
    renderer.beginFrame(theme.background);

    // 2. Editor writing canvas
    if (editorCardRect_.x > insets_.left + 1.0f) {
        renderer.drawSoftShadow(editorCardRect_, 12.0f * density_, 10.0f * density_, theme.shadow);
        renderer.fillRoundedRect(editorCardRect_, 12.0f * density_, theme.editorSurface);
        renderer.strokeRoundedRect(editorCardRect_, 12.0f * density_, 1.0f, theme.divider);
    } else {
        renderer.fillRect(editorCardRect_, theme.editorSurface);
    }

    // 3. Editor text content, selection, handles, caret
    editor.render(renderer, text, doc, theme);

    // 4. Top & bottom app toolbars + crisp hairline dividers
    renderTopBar(renderer, text, icons, doc, notes, theme);
    renderer.fillRect(RectF{insets_.left, topBarRect_.bottom(), static_cast<float>(screenW_) - insets_.left - insets_.right, 1.0f},
                      theme.divider);

    renderer.fillRect(RectF{insets_.left, bottomBarRect_.y - 1.0f, static_cast<float>(screenW_) - insets_.left - insets_.right, 1.0f},
                      theme.divider);
    renderBottomBar(renderer, text, doc, notes, theme);

    // 5. Floating selection toolbar when text is selected
    if (showSelectionBar_) {
        renderSelectionToolbar(renderer, text, icons, theme);
    }

    // 6. Optional live performance diagnostics HUD
    if (showDiagnostics) {
        renderDiagnostics(renderer, text, theme, metrics);
    }

    // 7. Modal overlays & dropdown menu
    if (overlay_ == OverlayMode::MoreMenu) {
        renderMoreMenu(renderer, text, icons, theme);
    } else if (overlay_ == OverlayMode::NotesSheet) {
        renderNotesSheet(renderer, text, icons, notes, theme);
    } else if (overlay_ == OverlayMode::ConfirmDelete) {
        renderConfirmDelete(renderer, text, icons, theme);
    } else if (overlay_ == OverlayMode::ConfirmUnsaved) {
        renderConfirmUnsaved(renderer, text, icons, theme);
    }

    // 8. Transient toast
    if (toastVisible_) {
        renderToast(renderer, text, theme);
    }

    renderer.endFrame();
}

void UIManager::renderTopBar(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                             const Document&, const NoteManager& notes, const ThemeColors& theme) {
    renderer.fillRect(topBarRect_, theme.background);

    const float d = density_;
    const int titleFontPx = static_cast<int>(std::round(18.0f * d));
    const FontMetrics fm = text.metrics(FontRole::SemiBold, titleFontPx);
    const float titleX = topBarRect_.x + 16.0f * d;
    const float titleY = topBarRect_.y + (topBarRect_.h - static_cast<float>(fm.height)) * 0.5f;

    if (titlePressed_) {
        const float tw = static_cast<float>(text.measureWidth(FontRole::SemiBold, titleFontPx, "Notepad"));
        renderer.fillRoundedRect(RectF{titleX - 8.0f * d, topBarRect_.y + 8.0f * d,
                                       tw + 38.0f * d, topBarRect_.h - 16.0f * d},
                                 8.0f * d, theme.buttonPressed);
    }

    // Title: "Notepad" + subtle note count badge when saved notes exist
    text.drawText(renderer, FontRole::SemiBold, titleFontPx, "Notepad", titleX, titleY, theme.primaryText);
    const float titleW = static_cast<float>(text.measureWidth(FontRole::SemiBold, titleFontPx, "Notepad"));

    if (!notes.notes().empty()) {
        const std::string countStr = std::to_string(notes.notes().size());
        const int badgeFontPx = static_cast<int>(std::round(11.0f * d));
        const float cw = static_cast<float>(text.measureWidth(FontRole::SemiBold, badgeFontPx, countStr));
        const FontMetrics bfm = text.metrics(FontRole::SemiBold, badgeFontPx);
        const float pillH = 20.0f * d;
        const float pillW = std::max(pillH, cw + 12.0f * d);
        const float pillX = titleX + titleW + 8.0f * d;
        const float pillY = topBarRect_.y + (topBarRect_.h - pillH) * 0.5f;
        renderer.fillRoundedRect(RectF{pillX, pillY, pillW, pillH}, pillH * 0.5f, theme.accentSubtle);
        text.drawText(renderer, FontRole::SemiBold, badgeFontPx, countStr,
                      pillX + (pillW - cw) * 0.5f,
                      pillY + (pillH - static_cast<float>(bfm.height)) * 0.5f,
                      theme.accent);
    }

    btnNew_.render(renderer, text, icons, theme, d);
    btnSave_.render(renderer, text, icons, theme, d);
    btnMore_.render(renderer, text, icons, theme, d);
}

void UIManager::renderBottomBar(Renderer& renderer, TextRenderer& text, const Document& doc,
                                const NoteManager& notes, const ThemeColors& theme) {
    renderer.fillRect(bottomBarRect_, theme.background);

    const float d = density_;
    const int fontPx = static_cast<int>(std::round(12.0f * d));
    const FontMetrics fm = text.metrics(FontRole::Medium, fontPx);
    const float textY = bottomBarRect_.y + (bottomBarRect_.h - static_cast<float>(fm.height)) * 0.5f;

    // Left: char & word count
    const std::string charsStr = utf8::formatWithCommas(doc.charCount()) + (doc.charCount() == 1 ? " char" : " chars");
    const std::string wordsStr = utf8::formatWithCommas(doc.wordCount()) + (doc.wordCount() == 1 ? " word" : " words");
    const std::string stats = charsStr + "  ·  " + wordsStr;
    text.drawText(renderer, FontRole::Medium, fontPx, stats,
                  bottomBarRect_.x + 16.0f * d, textY, theme.secondaryText);

    // Right: document status + colored indicator dot
    std::string statusText;
    Color dotColor = theme.statusSaved;
    if (doc.isModified()) {
        statusText = "Unsaved";
        dotColor = theme.statusUnsaved;
    } else if (notes.activeNoteExistsOnDisk()) {
        statusText = "Saved";
        dotColor = theme.statusSaved;
    } else {
        statusText = "New note";
        dotColor = theme.secondaryText.withAlpha(140);
    }

    const float statusW = static_cast<float>(text.measureWidth(FontRole::Medium, fontPx, statusText));
    const float rightX = bottomBarRect_.right() - 16.0f * d;
    const float labelX = rightX - statusW;
    text.drawText(renderer, FontRole::Medium, fontPx, statusText, labelX, textY,
                  doc.isModified() ? theme.primaryText : theme.secondaryText);

    const float dotR = 3.2f * d;
    renderer.fillCircle(labelX - 9.0f * d, bottomBarRect_.y + bottomBarRect_.h * 0.5f, dotR, dotColor);
}

void UIManager::renderSelectionToolbar(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                                       const ThemeColors& theme) {
    const float d = density_;
    const float radius = 10.0f * d;
    renderer.drawSoftShadow(selectionBarRect_, radius, 8.0f * d, theme.shadow);
    renderer.fillRoundedRect(selectionBarRect_, radius, theme.menuSurface);
    renderer.strokeRoundedRect(selectionBarRect_, radius, 1.0f, theme.divider);

    btnSelCut_.render(renderer, text, icons, theme, d);
    btnSelCopy_.render(renderer, text, icons, theme, d);
    btnSelPaste_.render(renderer, text, icons, theme, d);
    btnSelAll_.render(renderer, text, icons, theme, d);
}

void UIManager::renderMoreMenu(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                               const ThemeColors& theme) {
    // Subtle click-away scrim (almost transparent so content remains legible)
    renderer.fillRect(RectF{0.0f, 0.0f, static_cast<float>(screenW_), static_cast<float>(screenH_)},
                      Color{0, 0, 0, 18});

    const float d = density_;
    const float radius = 12.0f * d;
    renderer.drawSoftShadow(menuRect_, radius, 14.0f * d, theme.shadow);
    renderer.fillRoundedRect(menuRect_, radius, theme.menuSurface);
    renderer.strokeRoundedRect(menuRect_, radius, 1.0f, theme.divider);

    auto drawDividerAfter = [&](const Button& b) {
        renderer.fillRect(RectF{menuRect_.x + 12.0f * d, b.bounds().bottom() + 4.0f * d,
                                menuRect_.w - 24.0f * d, 1.0f},
                          theme.divider);
    };

    btnMenuNotes_.render(renderer, text, icons, theme, d);
    drawDividerAfter(btnMenuNotes_);

    btnMenuUndo_.render(renderer, text, icons, theme, d);
    btnMenuRedo_.render(renderer, text, icons, theme, d);
    btnMenuSelectAll_.render(renderer, text, icons, theme, d);
    drawDividerAfter(btnMenuSelectAll_);

    btnMenuCut_.render(renderer, text, icons, theme, d);
    btnMenuCopy_.render(renderer, text, icons, theme, d);
    btnMenuPaste_.render(renderer, text, icons, theme, d);
    drawDividerAfter(btnMenuPaste_);

    btnMenuTheme_.render(renderer, text, icons, theme, d);
    btnMenuDiagnostics_.render(renderer, text, icons, theme, d);
    drawDividerAfter(btnMenuDiagnostics_);

    btnMenuDelete_.render(renderer, text, icons, theme, d);
}

void UIManager::renderNotesSheet(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                                 const NoteManager& notes, const ThemeColors& theme) {
    renderer.fillRect(RectF{0.0f, 0.0f, static_cast<float>(screenW_), static_cast<float>(screenH_)}, theme.scrim);

    const float d = density_;
    const float radius = 14.0f * d;
    renderer.drawSoftShadow(notesSheetRect_, radius, 18.0f * d, theme.shadow);
    renderer.fillRoundedRect(notesSheetRect_, radius, theme.menuSurface);
    renderer.strokeRoundedRect(notesSheetRect_, radius, 1.0f, theme.divider);

    // Header
    const int titleFontPx = static_cast<int>(std::round(17.0f * d));
    const FontMetrics fm = text.metrics(FontRole::SemiBold, titleFontPx);
    const float headerH = 60.0f * d;
    text.drawText(renderer, FontRole::SemiBold, titleFontPx, "Saved notes",
                  notesSheetRect_.x + 20.0f * d,
                  notesSheetRect_.y + (headerH - static_cast<float>(fm.height)) * 0.5f,
                  theme.primaryText);
    btnSheetNew_.render(renderer, text, icons, theme, d);
    btnSheetClose_.render(renderer, text, icons, theme, d);
    renderer.fillRect(RectF{notesSheetRect_.x, notesSheetRect_.y + headerH, notesSheetRect_.w, 1.0f}, theme.divider);

    // Scrollable note list
    renderer.setClipRect(notesListRect_);
    const auto& list = notes.notes();
    if (list.empty()) {
        const int emptyFontPx = static_cast<int>(std::round(14.0f * d));
        const std::string msg = "No saved notes yet";
        const float mw = static_cast<float>(text.measureWidth(FontRole::Medium, emptyFontPx, msg));
        const FontMetrics efm = text.metrics(FontRole::Medium, emptyFontPx);
        text.drawText(renderer, FontRole::Medium, emptyFontPx, msg,
                      notesListRect_.x + (notesListRect_.w - mw) * 0.5f,
                      notesListRect_.y + (notesListRect_.h - static_cast<float>(efm.height)) * 0.5f - 10.0f * d,
                      theme.secondaryText);
    } else {
        const int rowTitlePx = static_cast<int>(std::round(15.0f * d));
        const int rowPreviewPx = static_cast<int>(std::round(13.0f * d));
        for (size_t i = 0; i < list.size() && i < noteRows_.size(); ++i) {
            const auto& meta = list[i];
            const auto& hit = noteRows_[i];
            if (hit.rowRect.bottom() < notesListRect_.y || hit.rowRect.y > notesListRect_.bottom()) {
                continue;
            }
            const bool isActive = (meta.id == notes.activeNoteId());
            if (pressedNoteRow_ == static_cast<int>(i)) {
                renderer.fillRect(hit.rowRect, theme.buttonPressed);
            } else if (isActive) {
                renderer.fillRect(hit.rowRect, theme.accentSubtle);
            }
            if (isActive) {
                renderer.fillRect(RectF{hit.rowRect.x, hit.rowRect.y + 12.0f * d, 3.0f * d, hit.rowRect.h - 24.0f * d},
                                  theme.accent);
            }

            const float textX = hit.rowRect.x + 20.0f * d;
            const float maxTextW = hit.deleteRect.x - textX - 8.0f * d;
            text.drawText(renderer, FontRole::SemiBold, rowTitlePx, meta.title,
                          textX, hit.rowRect.y + 14.0f * d,
                          isActive ? theme.accent : theme.primaryText, maxTextW);

            const std::string sub = meta.preview + "  ·  " + utf8::formatWithCommas(meta.wordCount) + "w";
            text.drawText(renderer, FontRole::Body, rowPreviewPx, sub,
                          textX, hit.rowRect.y + 40.0f * d,
                          theme.secondaryText, maxTextW);

            // Per-note delete button
            if (pressedNoteDelete_ == static_cast<int>(i)) {
                renderer.fillRoundedRect(hit.deleteRect.inset(4.0f * d, 4.0f * d), 8.0f * d, theme.dangerSubtle);
            }
            const float iconSz = 18.0f * d;
            icons.drawIcon(renderer, IconId::Trash,
                           RectF{hit.deleteRect.x + (hit.deleteRect.w - iconSz) * 0.5f,
                                 hit.deleteRect.y + (hit.deleteRect.h - iconSz) * 0.5f,
                                 iconSz, iconSz},
                           pressedNoteDelete_ == static_cast<int>(i) ? theme.danger : theme.secondaryText);

            if (i + 1 < list.size()) {
                renderer.fillRect(RectF{hit.rowRect.x + 20.0f * d, hit.rowRect.bottom() - 1.0f,
                                        hit.rowRect.w - 40.0f * d, 1.0f},
                                  theme.divider);
            }
        }
    }
    renderer.clearClipRect();
}

void UIManager::renderConfirmDelete(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                                    const ThemeColors& theme) {
    renderer.fillRect(RectF{0.0f, 0.0f, static_cast<float>(screenW_), static_cast<float>(screenH_)}, theme.scrim);
    const float d = density_;
    const float radius = 14.0f * d;
    renderer.drawSoftShadow(dialogRect_, radius, 18.0f * d, theme.shadow);
    renderer.fillRoundedRect(dialogRect_, radius, theme.menuSurface);
    renderer.strokeRoundedRect(dialogRect_, radius, 1.0f, theme.divider);

    const float pad = 20.0f * d;
    text.drawText(renderer, FontRole::SemiBold, static_cast<int>(std::round(17.0f * d)),
                  "Delete note?", dialogRect_.x + pad, dialogRect_.y + pad, theme.primaryText);

    const std::string body = "Remove \"" + pendingDeleteTitle_ + "\" permanently from this device.";
    const int bodyPx = static_cast<int>(std::round(13.5f * d));
    const float maxBodyW = dialogRect_.w - pad * 2.0f;
    const float lineStep = 19.5f * d;
    float y = dialogRect_.y + pad + 34.0f * d;

    // Simple word wrap (max 2 lines) so dialog messages read naturally without early truncation.
    size_t pos = 0;
    int lineIdx = 0;
    while (pos < body.size() && lineIdx < 2) {
        while (pos < body.size() && body[pos] == ' ') ++pos;
        if (pos >= body.size()) break;
        const std::string_view rem = std::string_view(body).substr(pos);
        if (lineIdx == 1 || static_cast<float>(text.measureWidth(FontRole::Body, bodyPx, rem)) <= maxBodyW) {
            text.drawText(renderer, FontRole::Body, bodyPx, rem, dialogRect_.x + pad, y,
                          theme.secondaryText, maxBodyW);
            break;
        }
        size_t fit = rem.size();
        size_t lastSpace = std::string_view::npos;
        size_t scan = 0;
        while (scan < rem.size()) {
            const size_t next = utf8::nextCharBoundary(rem, scan);
            if (static_cast<float>(text.measureWidth(FontRole::Body, bodyPx, rem.substr(0, next))) > maxBodyW) {
                fit = (lastSpace != std::string_view::npos) ? lastSpace : scan;
                break;
            }
            if (rem[scan] == ' ') {
                lastSpace = scan;
            }
            scan = next;
        }
        text.drawText(renderer, FontRole::Body, bodyPx, rem.substr(0, fit),
                      dialogRect_.x + pad, y, theme.secondaryText);
        pos += fit;
        y += lineStep;
        ++lineIdx;
    }

    btnDialogCancel_.render(renderer, text, icons, theme, d);
    btnDialogConfirm_.render(renderer, text, icons, theme, d);
}

void UIManager::renderConfirmUnsaved(Renderer& renderer, TextRenderer& text, IconRenderer& icons,
                                     const ThemeColors& theme) {
    renderer.fillRect(RectF{0.0f, 0.0f, static_cast<float>(screenW_), static_cast<float>(screenH_)}, theme.scrim);
    const float d = density_;
    const float radius = 14.0f * d;
    renderer.drawSoftShadow(dialogRect_, radius, 18.0f * d, theme.shadow);
    renderer.fillRoundedRect(dialogRect_, radius, theme.menuSurface);
    renderer.strokeRoundedRect(dialogRect_, radius, 1.0f, theme.divider);

    const float pad = 20.0f * d;
    text.drawText(renderer, FontRole::SemiBold, static_cast<int>(std::round(17.0f * d)),
                  "Unsaved changes", dialogRect_.x + pad, dialogRect_.y + pad, theme.primaryText);

    text.drawText(renderer, FontRole::Body, static_cast<int>(std::round(13.5f * d)),
                  "Save this note before switching?", dialogRect_.x + pad, dialogRect_.y + pad + 34.0f * d,
                  theme.secondaryText, dialogRect_.w - pad * 2.0f);

    btnDialogCancel_.render(renderer, text, icons, theme, d);
    btnDialogSecondary_.render(renderer, text, icons, theme, d);
    btnDialogConfirm_.render(renderer, text, icons, theme, d);
}

void UIManager::renderToast(Renderer& renderer, TextRenderer& text, const ThemeColors& theme) {
    const float d = density_;
    const int fontPx = static_cast<int>(std::round(13.0f * d));
    const float tw = static_cast<float>(text.measureWidth(FontRole::Medium, fontPx, toastMessage_));
    const FontMetrics fm = text.metrics(FontRole::Medium, fontPx);
    const float pillW = tw + 28.0f * d;
    const float pillH = 36.0f * d;
    const float pillX = (static_cast<float>(screenW_) - pillW) * 0.5f;
    const float pillY = bottomBarRect_.y - pillH - (showSelectionBar_ ? 66.0f * d : 14.0f * d);
    RectF r{pillX, pillY, pillW, pillH};
    renderer.drawSoftShadow(r, pillH * 0.5f, 6.0f * d, theme.shadow);
    renderer.fillRoundedRect(r, pillH * 0.5f, theme.toastBackground);
    text.drawText(renderer, FontRole::Medium, fontPx, toastMessage_,
                  pillX + 14.0f * d, pillY + (pillH - static_cast<float>(fm.height)) * 0.5f,
                  theme.toastText);
}

void UIManager::renderDiagnostics(Renderer& renderer, TextRenderer& text, const ThemeColors& theme,
                                  const PerformanceMetrics& metrics) {
    const MetricsSnapshot snap = metrics.snapshot();
    const float d = density_;
    const int fontPx = static_cast<int>(std::round(10.5f * d));
    char line1[96];
    char line2[96];
    char line3[96];
    std::snprintf(line1, sizeof(line1), "%s (%s%s)",
                  metrics.rendererName(),
                  metrics.isAccelerated() ? "GPU" : "SW",
                  metrics.isVsyncEnabled() ? "+VSync" : "");
    std::snprintf(line2, sizeof(line2), "Frame: %.2fms avg / %.2fms max | In: %.2fms",
                  snap.avgFrameMs, snap.maxFrameMs, snap.lastInputLatencyMs);
    const uint64_t totalLookups = snap.textCacheHits + snap.textCacheMisses;
    const double hitPct = totalLookups > 0
                              ? (100.0 * static_cast<double>(snap.textCacheHits) / static_cast<double>(totalLookups))
                              : 0.0;
    std::snprintf(line3, sizeof(line3), "RSS: %.1fMB | Cache: %.0f%% (%zu) | DC: %llu",
                  snap.rssMegabytes, hitPct, snap.textCacheEntries,
                  static_cast<unsigned long long>(snap.drawCalls));

    const float pad = 8.0f * d;
    const float w1 = static_cast<float>(text.measureWidth(FontRole::Medium, fontPx, line1));
    const float w2 = static_cast<float>(text.measureWidth(FontRole::Body, fontPx, line2));
    const float w3 = static_cast<float>(text.measureWidth(FontRole::Body, fontPx, line3));
    const float boxW = std::max({w1, w2, w3}) + pad * 2.0f;
    const float lineH = 14.5f * d;
    const float boxH = lineH * 3.0f + pad * 2.0f;
    const float bottomOffset = showSelectionBar_ ? 68.0f * d : 12.0f * d;
    RectF box{editorViewport_.right() - boxW - 10.0f * d,
              editorViewport_.bottom() - boxH - bottomOffset,
              boxW, boxH};

    renderer.fillRoundedRect(box, 8.0f * d, theme.toastBackground.withAlpha(220));
    text.drawText(renderer, FontRole::Medium, fontPx, line1, box.x + pad, box.y + pad, theme.accent);
    text.drawText(renderer, FontRole::Body, fontPx, line2, box.x + pad, box.y + pad + lineH, theme.toastText);
    text.drawText(renderer, FontRole::Body, fontPx, line3, box.x + pad, box.y + pad + lineH * 2.0f, theme.toastText);
}

} // namespace notepad
