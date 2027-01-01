#include "editor/Document.hpp"

#include "editor/Utf8.hpp"

#include <algorithm>
#include <chrono>

namespace notepad {

Document::Document() {
    lineStarts_.push_back(0);
}

uint64_t Document::currentTimestampMs() noexcept {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void Document::loadContent(std::string_view text, bool markModified) {
    text_ = utf8::normalizeLineEndings(text);
    anchor_ = 0;
    caret_ = 0;
    clearComposingBounds();
    modified_ = markModified;
    undoStack_.clear();
    rebuildLineIndex();
    updateStats();
    bumpVersion();
}

void Document::clearDocument() {
    loadContent("", false);
}

void Document::markSaved() noexcept {
    if (modified_) {
        modified_ = false;
        bumpVersion();
    }
}

void Document::rebuildLineIndex() {
    lineStarts_.clear();
    lineStarts_.push_back(0);
    for (size_t i = 0; i < text_.size(); ++i) {
        if (text_[i] == '\n') {
            lineStarts_.push_back(i + 1);
        }
    }
}

void Document::updateStats() noexcept {
    charCount_ = utf8::codepointCount(text_);
    wordCount_ = utf8::wordCount(text_);
}

std::string_view Document::lineView(size_t lineIndex) const noexcept {
    if (lineIndex >= lineStarts_.size()) {
        return {};
    }
    const size_t start = lineStarts_[lineIndex];
    size_t end = (lineIndex + 1 < lineStarts_.size()) ? lineStarts_[lineIndex + 1] : text_.size();
    if (end > start && text_[end - 1] == '\n') {
        --end;
    }
    return std::string_view(text_).substr(start, end - start);
}

size_t Document::lineOfOffset(size_t bytePos) const noexcept {
    const size_t clamped = std::min(bytePos, text_.size());
    auto it = std::upper_bound(lineStarts_.begin(), lineStarts_.end(), clamped);
    if (it == lineStarts_.begin()) {
        return 0;
    }
    return static_cast<size_t>((it - lineStarts_.begin()) - 1);
}

std::string Document::derivedTitle(size_t maxCodepoints) const {
    for (size_t i = 0; i < lineStarts_.size(); ++i) {
        const std::string_view line = lineView(i);
        size_t start = 0;
        while (start < line.size()) {
            size_t next = start;
            const uint32_t cp = utf8::decodeNext(line, next);
            if (!utf8::isWhitespace(cp)) {
                break;
            }
            start = next;
        }
        if (start >= line.size()) {
            continue;
        }
        std::string_view trimmed = line.substr(start);
        // Trim trailing whitespace
        size_t end = trimmed.size();
        while (end > 0) {
            size_t prev = utf8::prevCharBoundary(trimmed, end);
            size_t tmp = prev;
            const uint32_t cp = utf8::decodeNext(trimmed, tmp);
            if (!utf8::isWhitespace(cp)) {
                break;
            }
            end = prev;
        }
        trimmed = trimmed.substr(0, end);

        size_t pos = 0;
        size_t count = 0;
        while (pos < trimmed.size() && count < maxCodepoints) {
            utf8::decodeNext(trimmed, pos);
            ++count;
        }
        if (pos < trimmed.size()) {
            std::string title(trimmed.substr(0, pos));
            title.append("...");
            return title;
        }
        return std::string(trimmed);
    }
    return "Untitled note";
}

std::string Document::derivedPreview(size_t maxCodepoints) const {
    bool skippedFirstNonEmpty = false;
    std::string preview;
    for (size_t i = 0; i < lineStarts_.size(); ++i) {
        const std::string_view line = lineView(i);
        size_t start = 0;
        while (start < line.size()) {
            size_t next = start;
            if (!utf8::isWhitespace(utf8::decodeNext(line, next))) {
                break;
            }
            start = next;
        }
        if (start >= line.size()) {
            continue;
        }
        if (!skippedFirstNonEmpty) {
            skippedFirstNonEmpty = true;
            continue;
        }
        if (!preview.empty()) {
            preview.push_back(' ');
        }
        preview.append(line.substr(start));
        if (utf8::codepointCount(preview) >= maxCodepoints) {
            break;
        }
    }
    if (preview.empty()) {
        return "No additional text";
    }
    size_t pos = 0;
    size_t count = 0;
    while (pos < preview.size() && count < maxCodepoints) {
        utf8::decodeNext(preview, pos);
        ++count;
    }
    if (pos < preview.size()) {
        preview.resize(pos);
        preview.append("...");
    }
    return preview;
}

TextRange Document::selectionRange() const noexcept {
    if (anchor_ <= caret_) {
        return TextRange{anchor_, caret_};
    }
    return TextRange{caret_, anchor_};
}

std::string_view Document::selectedText() const noexcept {
    const TextRange r = selectionRange();
    return std::string_view(text_).substr(r.start, r.length());
}

void Document::setSelection(size_t anchorByte, size_t caretByte, bool cancelComposingText) noexcept {
    if (cancelComposingText && composingHasActive_) {
        finishComposingText();
    }
    const size_t newAnchor = utf8::snapToBoundary(text_, anchorByte);
    const size_t newCaret = utf8::snapToBoundary(text_, caretByte);
    if (newAnchor != anchor_ || newCaret != caret_) {
        anchor_ = newAnchor;
        caret_ = newCaret;
        undoStack_.breakCoalescing();
        bumpVersion();
    }
}

void Document::setCaret(size_t bytePos, bool extendSelection, bool cancelComposingText) noexcept {
    const size_t snapped = utf8::snapToBoundary(text_, bytePos);
    if (extendSelection) {
        setSelection(anchor_, snapped, cancelComposingText);
    } else {
        setSelection(snapped, snapped, cancelComposingText);
    }
}

void Document::selectAll() noexcept {
    setSelection(0, text_.size(), true);
}

void Document::collapseSelectionToEnd() noexcept {
    const TextRange r = selectionRange();
    setSelection(r.end, r.end, true);
}

void Document::collapseSelectionToStart() noexcept {
    const TextRange r = selectionRange();
    setSelection(r.start, r.start, true);
}

void Document::clearComposingBounds() noexcept {
    composingStart_ = 0;
    composingEnd_ = 0;
    composingOriginalText_.clear();
    composingHasActive_ = false;
}

void Document::commitPendingComposingToUndo() {
    if (!composingHasActive_) {
        return;
    }
    const std::string currentComposing = text_.substr(composingStart_, composingEnd_ - composingStart_);
    if (currentComposing != composingOriginalText_) {
        EditCommand cmd;
        cmd.position = composingStart_;
        cmd.removedText = std::move(composingOriginalText_);
        cmd.insertedText = currentComposing;
        cmd.anchorBefore = composingStart_;
        cmd.caretBefore = composingStart_ + cmd.removedText.size();
        cmd.anchorAfter = anchor_;
        cmd.caretAfter = caret_;
        cmd.timestampMs = currentTimestampMs();
        cmd.coalesceable = false;
        undoStack_.push(std::move(cmd));
    }
    clearComposingBounds();
}

void Document::applyMutation(size_t startByte, size_t endByte, std::string_view replacement,
                             size_t newAnchor, size_t newCaret,
                             bool recordUndo, bool coalesce) {
    const size_t s = utf8::snapToBoundary(text_, std::min(startByte, endByte));
    const size_t e = utf8::snapToBoundary(text_, std::max(startByte, endByte));

    const std::string normalized = utf8::normalizeLineEndings(replacement);
    if (s == e && normalized.empty()) {
        return;
    }

    if (recordUndo) {
        EditCommand cmd;
        cmd.position = s;
        cmd.removedText = text_.substr(s, e - s);
        cmd.insertedText = normalized;
        cmd.anchorBefore = anchor_;
        cmd.caretBefore = caret_;
        cmd.anchorAfter = newAnchor;
        cmd.caretAfter = newCaret;
        cmd.timestampMs = currentTimestampMs();
        cmd.coalesceable = coalesce;
        undoStack_.push(std::move(cmd));
    }

    text_.replace(s, e - s, normalized);
    anchor_ = utf8::snapToBoundary(text_, newAnchor);
    caret_ = utf8::snapToBoundary(text_, newCaret);
    modified_ = true;
    rebuildLineIndex();
    updateStats();
    bumpVersion();
}

bool Document::insertText(std::string_view input, bool recordUndo, bool coalesce) {
    if (composingHasActive_) {
        finishComposingText();
    }
    const std::string normalized = utf8::normalizeLineEndings(input);
    if (normalized.empty()) {
        return false;
    }
    const TextRange r = selectionRange();
    const size_t newPos = r.start + normalized.size();
    applyMutation(r.start, r.end, normalized, newPos, newPos, recordUndo, coalesce && r.empty());
    return true;
}

bool Document::replaceRange(size_t startByte, size_t endByte, std::string_view replacement,
                            bool recordUndo, bool coalesce) {
    if (composingHasActive_) {
        finishComposingText();
    }
    const size_t s = utf8::snapToBoundary(text_, std::min(startByte, endByte));
    const std::string normalized = utf8::normalizeLineEndings(replacement);
    const size_t newPos = s + normalized.size();
    applyMutation(s, std::max(startByte, endByte), normalized, newPos, newPos, recordUndo, coalesce);
    return true;
}

bool Document::deleteSelection() {
    if (!hasSelection()) {
        return false;
    }
    if (composingHasActive_) {
        finishComposingText();
    }
    const TextRange r = selectionRange();
    applyMutation(r.start, r.end, "", r.start, r.start, true, false);
    return true;
}

bool Document::deleteBackward() {
    if (composingHasActive_) {
        finishComposingText();
    }
    if (hasSelection()) {
        return deleteSelection();
    }
    if (caret_ == 0) {
        return false;
    }
    const size_t prev = utf8::prevCharBoundary(text_, caret_);
    applyMutation(prev, caret_, "", prev, prev, true, true);
    return true;
}

bool Document::deleteForward() {
    if (composingHasActive_) {
        finishComposingText();
    }
    if (hasSelection()) {
        return deleteSelection();
    }
    if (caret_ >= text_.size()) {
        return false;
    }
    const size_t next = utf8::nextCharBoundary(text_, caret_);
    applyMutation(caret_, next, "", caret_, caret_, true, false);
    return true;
}

bool Document::deleteBackwardWord() {
    if (composingHasActive_) {
        finishComposingText();
    }
    if (hasSelection()) {
        return deleteSelection();
    }
    if (caret_ == 0) {
        return false;
    }
    const size_t wordStart = utf8::findPrevWordBoundary(text_, caret_);
    applyMutation(wordStart, caret_, "", wordStart, wordStart, true, false);
    return true;
}

void Document::setComposingText(std::string_view text, int newCursorPosition) {
    const std::string normalized = utf8::normalizeLineEndings(text);
    size_t start = 0;
    size_t end = 0;

    if (!composingHasActive_) {
        const TextRange sel = selectionRange();
        start = sel.start;
        end = sel.end;
        composingOriginalText_ = text_.substr(start, end - start);
        composingHasActive_ = true;
    } else {
        start = composingStart_;
        end = composingEnd_;
    }

    text_.replace(start, end - start, normalized);
    composingStart_ = start;
    composingEnd_ = start + normalized.size();

    // Per Android InputConnection.setComposingText specification:
    // If newCursorPosition > 0: relative to end of text minus 1.
    // If newCursorPosition <= 0: relative to start of text.
    size_t newCaret = composingEnd_;
    if (newCursorPosition > 0) {
        newCaret = utf8::stepUtf16(text_, composingEnd_, newCursorPosition - 1);
    } else {
        newCaret = utf8::stepUtf16(text_, composingStart_, newCursorPosition);
    }
    anchor_ = newCaret;
    caret_ = newCaret;
    modified_ = true;

    if (normalized.empty() && composingOriginalText_.empty()) {
        clearComposingBounds();
    }

    rebuildLineIndex();
    updateStats();
    bumpVersion();
}

void Document::commitComposingOrText(std::string_view text, int newCursorPosition) {
    const std::string normalized = utf8::normalizeLineEndings(text);

    if (composingHasActive_) {
        const size_t start = composingStart_;
        const size_t end = composingEnd_;
        std::string orig = std::move(composingOriginalText_);
        clearComposingBounds();

        text_.replace(start, end - start, normalized);
        const size_t committedEnd = start + normalized.size();
        size_t newCaret = committedEnd;
        if (newCursorPosition > 0) {
            newCaret = utf8::stepUtf16(text_, committedEnd, newCursorPosition - 1);
        } else {
            newCaret = utf8::stepUtf16(text_, start, newCursorPosition);
        }
        anchor_ = newCaret;
        caret_ = newCaret;

        if (orig != normalized) {
            EditCommand cmd;
            cmd.position = start;
            cmd.removedText = std::move(orig);
            cmd.insertedText = normalized;
            cmd.anchorBefore = start;
            cmd.caretBefore = start + cmd.removedText.size();
            cmd.anchorAfter = anchor_;
            cmd.caretAfter = caret_;
            cmd.timestampMs = currentTimestampMs();
            cmd.coalesceable = (cmd.removedText.empty() && normalized.size() <= 4);
            undoStack_.push(std::move(cmd));
        }

        modified_ = true;
        rebuildLineIndex();
        updateStats();
        bumpVersion();
    } else {
        const TextRange sel = selectionRange();
        if (sel.empty() && normalized.empty()) {
            return;
        }
        const size_t newCaretBase = sel.start + normalized.size();
        const bool coalesce = sel.empty() && (utf8::codepointCount(normalized) == 1);
        applyMutation(sel.start, sel.end, normalized, newCaretBase, newCaretBase, true, coalesce);
        if (newCursorPosition != 1) {
            size_t adjusted = (newCursorPosition > 0)
                                  ? utf8::stepUtf16(text_, newCaretBase, newCursorPosition - 1)
                                  : utf8::stepUtf16(text_, sel.start, newCursorPosition);
            anchor_ = adjusted;
            caret_ = adjusted;
            bumpVersion();
        }
    }
}

void Document::finishComposingText() noexcept {
    if (!composingHasActive_) {
        return;
    }
    commitPendingComposingToUndo();
    bumpVersion();
}

void Document::cancelComposingText() {
    if (!composingHasActive_) {
        return;
    }
    text_.replace(composingStart_, composingEnd_ - composingStart_, composingOriginalText_);
    anchor_ = composingStart_;
    caret_ = composingStart_ + composingOriginalText_.size();
    clearComposingBounds();
    rebuildLineIndex();
    updateStats();
    bumpVersion();
}

bool Document::deleteSurroundingUtf16(int beforeUnits, int afterUnits) {
    if (composingHasActive_) {
        finishComposingText();
    }
    const TextRange sel = selectionRange();
    const size_t delStart = (beforeUnits > 0) ? utf8::stepUtf16(text_, sel.start, -beforeUnits) : sel.start;
    const size_t delEnd = (afterUnits > 0) ? utf8::stepUtf16(text_, sel.end, afterUnits) : sel.end;
    if (delStart == sel.start && delEnd == sel.end) {
        return false;
    }
    // Preserve selection if both before/after deleted around it, otherwise collapse to delStart.
    if (sel.empty()) {
        applyMutation(delStart, delEnd, "", delStart, delStart, true, (beforeUnits == 1 && afterUnits == 0));
    } else {
        const size_t newSelLen = sel.end - sel.start;
        if (delStart < sel.start) {
            applyMutation(delStart, sel.start, "", delStart, delStart + newSelLen, true, false);
        }
        if (afterUnits > 0) {
            const size_t curEnd = delStart + newSelLen;
            const size_t postEnd = utf8::stepUtf16(text_, curEnd, afterUnits);
            if (postEnd > curEnd) {
                applyMutation(curEnd, postEnd, "", delStart, curEnd, true, false);
            }
        }
    }
    return true;
}

bool Document::deleteSurroundingCodepoints(int beforeCount, int afterCount) {
    if (composingHasActive_) {
        finishComposingText();
    }
    const TextRange sel = selectionRange();
    const size_t delStart = (beforeCount > 0) ? utf8::stepCodepoints(text_, sel.start, -beforeCount) : sel.start;
    const size_t delEnd = (afterCount > 0) ? utf8::stepCodepoints(text_, sel.end, afterCount) : sel.end;
    if (delStart == sel.start && delEnd == sel.end) {
        return false;
    }
    applyMutation(delStart, delEnd, "", delStart, delStart, true, false);
    return true;
}

bool Document::undo() {
    if (composingHasActive_) {
        cancelComposingText();
        return true;
    }
    const EditCommand* cmd = undoStack_.popUndo();
    if (!cmd) {
        return false;
    }
    text_.replace(cmd->position, cmd->insertedText.size(), cmd->removedText);
    anchor_ = utf8::snapToBoundary(text_, cmd->anchorBefore);
    caret_ = utf8::snapToBoundary(text_, cmd->caretBefore);
    modified_ = true;
    rebuildLineIndex();
    updateStats();
    bumpVersion();
    return true;
}

bool Document::redo() {
    if (composingHasActive_) {
        finishComposingText();
    }
    const EditCommand* cmd = undoStack_.popRedo();
    if (!cmd) {
        return false;
    }
    text_.replace(cmd->position, cmd->removedText.size(), cmd->insertedText);
    anchor_ = utf8::snapToBoundary(text_, cmd->anchorAfter);
    caret_ = utf8::snapToBoundary(text_, cmd->caretAfter);
    modified_ = true;
    rebuildLineIndex();
    updateStats();
    bumpVersion();
    return true;
}

void Document::moveCaretLeft(bool extendSelection) {
    if (!extendSelection && hasSelection()) {
        collapseSelectionToStart();
        return;
    }
    setCaret(utf8::prevCharBoundary(text_, caret_), extendSelection);
}

void Document::moveCaretRight(bool extendSelection) {
    if (!extendSelection && hasSelection()) {
        collapseSelectionToEnd();
        return;
    }
    setCaret(utf8::nextCharBoundary(text_, caret_), extendSelection);
}

void Document::moveCaretWordLeft(bool extendSelection) {
    setCaret(utf8::findPrevWordBoundary(text_, caret_), extendSelection);
}

void Document::moveCaretWordRight(bool extendSelection) {
    setCaret(utf8::findNextWordBoundary(text_, caret_), extendSelection);
}

void Document::moveCaretLineStart(bool extendSelection) {
    const size_t lineIdx = lineOfOffset(caret_);
    setCaret(lineStarts_[lineIdx], extendSelection);
}

void Document::moveCaretLineEnd(bool extendSelection) {
    const size_t lineIdx = lineOfOffset(caret_);
    const size_t end = lineStarts_[lineIdx] + lineView(lineIdx).size();
    setCaret(end, extendSelection);
}

} // namespace notepad
