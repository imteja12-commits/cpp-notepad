#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace notepad {

struct EditCommand {
    size_t position{0};
    std::string removedText;
    std::string insertedText;
    size_t anchorBefore{0};
    size_t caretBefore{0};
    size_t anchorAfter{0};
    size_t caretAfter{0};
    uint64_t timestampMs{0};
    bool coalesceable{false};
};

class UndoStack {
public:
    static constexpr size_t kMaxHistory = 256;
    static constexpr uint64_t kCoalesceWindowMs = 600;

    void push(EditCommand cmd);
    void clear();

    bool canUndo() const noexcept { return !undo_.empty(); }
    bool canRedo() const noexcept { return !redo_.empty(); }

    const EditCommand* popUndo() noexcept;
    const EditCommand* popRedo() noexcept;

    size_t undoSize() const noexcept { return undo_.size(); }
    size_t redoSize() const noexcept { return redo_.size(); }

    void breakCoalescing() noexcept { allowCoalesce_ = false; }

private:
    std::vector<EditCommand> undo_;
    std::vector<EditCommand> redo_;
    EditCommand activeCommand_{};
    bool allowCoalesce_{false};
};

} // namespace notepad
