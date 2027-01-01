#include "editor/UndoStack.hpp"

#include <utility>

namespace notepad {

void UndoStack::push(EditCommand cmd) {
    redo_.clear();

    if (allowCoalesce_ && !undo_.empty() && cmd.coalesceable && undo_.back().coalesceable) {
        EditCommand& prev = undo_.back();
        const bool withinWindow =
            (cmd.timestampMs >= prev.timestampMs) &&
            ((cmd.timestampMs - prev.timestampMs) <= kCoalesceWindowMs);

        // Coalesce contiguous insertions (typing characters without newline/space break)
        const bool contiguousInsert =
            prev.removedText.empty() && cmd.removedText.empty() &&
            !prev.insertedText.empty() && !cmd.insertedText.empty() &&
            cmd.position == (prev.position + prev.insertedText.size()) &&
            cmd.insertedText != "\n" && cmd.insertedText != " ";

        // Coalesce contiguous backspaces
        const bool contiguousBackspace =
            prev.insertedText.empty() && cmd.insertedText.empty() &&
            !prev.removedText.empty() && !cmd.removedText.empty() &&
            (cmd.position + cmd.removedText.size()) == prev.position;

        if (withinWindow && contiguousInsert) {
            prev.insertedText.append(cmd.insertedText);
            prev.anchorAfter = cmd.anchorAfter;
            prev.caretAfter = cmd.caretAfter;
            prev.timestampMs = cmd.timestampMs;
            return;
        }
        if (withinWindow && contiguousBackspace) {
            prev.removedText.insert(0, cmd.removedText);
            prev.position = cmd.position;
            prev.anchorAfter = cmd.anchorAfter;
            prev.caretAfter = cmd.caretAfter;
            prev.timestampMs = cmd.timestampMs;
            return;
        }
    }

    if (undo_.size() >= kMaxHistory) {
        undo_.erase(undo_.begin());
    }
    undo_.push_back(std::move(cmd));
    allowCoalesce_ = undo_.back().coalesceable;
}

void UndoStack::clear() {
    undo_.clear();
    redo_.clear();
    allowCoalesce_ = false;
}

const EditCommand* UndoStack::popUndo() noexcept {
    if (undo_.empty()) {
        return nullptr;
    }
    activeCommand_ = std::move(undo_.back());
    undo_.pop_back();
    redo_.push_back(activeCommand_);
    allowCoalesce_ = false;
    return &redo_.back();
}

const EditCommand* UndoStack::popRedo() noexcept {
    if (redo_.empty()) {
        return nullptr;
    }
    activeCommand_ = std::move(redo_.back());
    redo_.pop_back();
    undo_.push_back(activeCommand_);
    allowCoalesce_ = false;
    return &undo_.back();
}

} // namespace notepad
