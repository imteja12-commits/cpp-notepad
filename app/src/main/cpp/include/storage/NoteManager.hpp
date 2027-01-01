#pragma once

#include "core/ThemeManager.hpp"
#include "editor/Document.hpp"
#include "storage/FileStorage.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace notepad {

struct NoteMeta {
    std::string id;
    std::string title;
    std::string preview;
    uint64_t updatedAtMs{0};
    size_t charCount{0};
    size_t wordCount{0};
};

struct AppState {
    std::string lastNoteId;
    ThemeMode themeMode{ThemeMode::Light};
    size_t caretByte{0};
    float scrollY{0.0f};
    bool hasUnsavedDraft{false};
};

class NoteManager {
public:
    explicit NoteManager(FileStorage storage);

    bool initialize();

    const std::vector<NoteMeta>& notes() const noexcept { return notes_; }
    const std::string& activeNoteId() const noexcept { return activeNoteId_; }
    const AppState& state() const noexcept { return state_; }
    bool activeNoteExistsOnDisk() const noexcept;

    // Creates a fresh unsaved note buffer (not written until explicitly saved).
    void newNote(Document& doc);

    // Saves current document explicitly (assigns an ID if new, updates index + state, clears draft).
    bool saveCurrentNote(Document& doc);

    // Opens a saved note by ID into doc.
    bool openNote(std::string_view noteId, Document& doc);

    // Deletes a saved note by ID. If it was active, clears doc or opens next available note.
    bool deleteNote(std::string_view noteId, Document& doc, bool& activeChanged);

    // Persists active draft & editor state (called on pause/terminate so edits survive restart).
    bool saveSessionState(const Document& doc, ThemeMode themeMode, float scrollY);

    // Restores the most recent document (including unsaved draft if present).
    bool restoreLastDocument(Document& doc);

    const NoteMeta* findMeta(std::string_view noteId) const noexcept;

private:
    bool loadIndex();
    bool saveIndex() const;
    bool loadState();
    std::string generateNoteId() const;
    void sortNotesByRecent();
    static uint64_t nowUnixMs() noexcept;

    FileStorage storage_;
    std::vector<NoteMeta> notes_;
    std::string activeNoteId_;
    AppState state_{};
};

} // namespace notepad
