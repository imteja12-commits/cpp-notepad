#pragma once

#include "editor/UndoStack.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace notepad {

struct TextRange {
    size_t start{0};
    size_t end{0};

    constexpr bool empty() const noexcept { return start == end; }
    constexpr size_t length() const noexcept { return end > start ? end - start : 0; }
};

class Document {
public:
    Document();

    // Load fresh content and reset history/modified state.
    void loadContent(std::string_view text, bool markModified = false);
    void clearDocument();
    void markSaved() noexcept;

    // Text inspection
    const std::string& text() const noexcept { return text_; }
    bool empty() const noexcept { return text_.empty(); }
    bool isModified() const noexcept { return modified_; }
    uint64_t version() const noexcept { return version_; }

    size_t charCount() const noexcept { return charCount_; }
    size_t wordCount() const noexcept { return wordCount_; }
    size_t lineCount() const noexcept { return lineStarts_.size(); }
    const std::vector<size_t>& lineStarts() const noexcept { return lineStarts_; }
    std::string_view lineView(size_t lineIndex) const noexcept;
    size_t lineOfOffset(size_t bytePos) const noexcept;
    std::string derivedTitle(size_t maxCodepoints = 48) const;
    std::string derivedPreview(size_t maxCodepoints = 96) const;

    // Caret & selection (UTF-8 byte offsets)
    size_t anchor() const noexcept { return anchor_; }
    size_t caret() const noexcept { return caret_; }
    bool hasSelection() const noexcept { return anchor_ != caret_; }
    TextRange selectionRange() const noexcept;
    std::string_view selectedText() const noexcept;
    void setSelection(size_t anchorByte, size_t caretByte, bool cancelComposingText = true) noexcept;
    void setCaret(size_t bytePos, bool extendSelection = false, bool cancelComposingText = true) noexcept;
    void selectAll() noexcept;
    void collapseSelectionToEnd() noexcept;
    void collapseSelectionToStart() noexcept;

    // Editing operations (all UTF-8 safe and undo-tracked)
    bool insertText(std::string_view input, bool recordUndo = true, bool coalesce = true);
    bool replaceRange(size_t startByte, size_t endByte, std::string_view replacement,
                      bool recordUndo = true, bool coalesce = false);
    bool deleteSelection();
    bool deleteBackward();
    bool deleteForward();
    bool deleteBackwardWord();

    // Android IME composing text & surrounding text APIs
    bool hasComposing() const noexcept { return composingEnd_ > composingStart_; }
    TextRange composingRange() const noexcept { return TextRange{composingStart_, composingEnd_}; }
    void setComposingText(std::string_view text, int newCursorPosition);
    void commitComposingOrText(std::string_view text, int newCursorPosition);
    void finishComposingText() noexcept;
    void cancelComposingText();
    bool deleteSurroundingUtf16(int beforeUnits, int afterUnits);
    bool deleteSurroundingCodepoints(int beforeCount, int afterCount);

    // Undo / Redo
    bool canUndo() const noexcept { return undoStack_.canUndo(); }
    bool canRedo() const noexcept { return undoStack_.canRedo(); }
    bool undo();
    bool redo();

    // Navigation helpers
    void moveCaretLeft(bool extendSelection);
    void moveCaretRight(bool extendSelection);
    void moveCaretWordLeft(bool extendSelection);
    void moveCaretWordRight(bool extendSelection);
    void moveCaretLineStart(bool extendSelection);
    void moveCaretLineEnd(bool extendSelection);

    // Optional custom timestamp provider for deterministic tests
    static uint64_t currentTimestampMs() noexcept;

private:
    void rebuildLineIndex();
    void updateStats() noexcept;
    void bumpVersion() noexcept { ++version_; }
    void applyMutation(size_t startByte, size_t endByte, std::string_view replacement,
                       size_t newAnchor, size_t newCaret,
                       bool recordUndo, bool coalesce);
    void clearComposingBounds() noexcept;
    void commitPendingComposingToUndo();

    std::string text_;
    std::vector<size_t> lineStarts_;
    size_t anchor_{0};
    size_t caret_{0};
    size_t composingStart_{0};
    size_t composingEnd_{0};
    std::string composingOriginalText_;
    bool composingHasActive_{false};

    size_t charCount_{0};
    size_t wordCount_{0};
    bool modified_{false};
    uint64_t version_{1};
    UndoStack undoStack_;
};

} // namespace notepad
