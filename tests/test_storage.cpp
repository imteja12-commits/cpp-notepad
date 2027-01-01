#include "storage/FileStorage.hpp"
#include "storage/NoteManager.hpp"
#include "test_framework.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace notepad;

namespace {
std::string makeTempDir(const char* label) {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    auto dir = std::filesystem::temp_directory_path() /
               ("cpp_notepad_test_" + std::string(label) + "_" + std::to_string(now));
    std::filesystem::create_directories(dir);
    return dir.string();
}
} // namespace

TEST_CASE(FileStorageAtomicRoundTripAndPathSafety) {
    EXPECT_TRUE(FileStorage::isSafeId("note_12345-abc"));
    EXPECT_FALSE(FileStorage::isSafeId(""));
    EXPECT_FALSE(FileStorage::isSafeId("../evil"));
    EXPECT_FALSE(FileStorage::isSafeId("a/b"));

    const std::string dir = makeTempDir("atomic");
    FileStorage storage(dir);
    EXPECT_TRUE(storage.ensureDirectories());

    const std::string payload = "Line 1\nUnicode: café नमस्ते 🚀\n\"Quotes\" \\ slash";
    const std::string path = storage.noteFilePath("test_note_1");
    EXPECT_TRUE(FileStorage::writeAtomic(path, payload));

    std::string loaded;
    EXPECT_TRUE(FileStorage::readAll(path, loaded));
    EXPECT_EQ(loaded, payload);
    EXPECT_TRUE(FileStorage::removeFile(path));
    EXPECT_FALSE(FileStorage::fileExists(path));

    std::filesystem::remove_all(dir);
}

TEST_CASE(FileStorageJsonEscapeRoundTrip) {
    const std::string orig = "Title: \"C++ Notepad\"\nLine\t2\\end\nEmoji: 🚀";
    const std::string esc = FileStorage::jsonEscape(orig);
    size_t pos = 0;
    std::string out;
    EXPECT_TRUE(FileStorage::jsonUnescape(esc, pos, out));
    EXPECT_EQ(out, orig);
}

TEST_CASE(NoteManagerCrudAndRestartRecovery) {
    const std::string dir = makeTempDir("mgr");
    std::string note1Id;
    std::string note2Id;

    {
        NoteManager mgr{FileStorage(dir)};
        EXPECT_TRUE(mgr.initialize());

        Document doc;
        doc.loadContent("First Note\nHello world", true);
        EXPECT_TRUE(mgr.saveCurrentNote(doc));
        note1Id = mgr.activeNoteId();
        EXPECT_FALSE(doc.isModified());
        EXPECT_EQ(mgr.notes().size(), size_t{1});

        mgr.newNote(doc);
        doc.loadContent("Second Note\nDraft body — café", true);
        EXPECT_TRUE(mgr.saveCurrentNote(doc));
        note2Id = mgr.activeNoteId();
        EXPECT_EQ(mgr.notes().size(), size_t{2});

        // Simulate unsaved edit before app background/restart
        doc.setCaret(doc.text().size());
        doc.insertText("\nUnsaved line", true, false);
        EXPECT_TRUE(doc.isModified());
        EXPECT_TRUE(mgr.saveSessionState(doc, ThemeMode::Dark, 142.5f));
    }

    // Re-open NoteManager to simulate fresh app launch
    {
        NoteManager mgr{FileStorage(dir)};
        EXPECT_TRUE(mgr.initialize());
        EXPECT_EQ(mgr.notes().size(), size_t{2});
        EXPECT_EQ(mgr.state().themeMode, ThemeMode::Dark);
        EXPECT_TRUE(mgr.state().hasUnsavedDraft);

        Document doc;
        EXPECT_TRUE(mgr.restoreLastDocument(doc));
        EXPECT_TRUE(doc.isModified());
        EXPECT_EQ(mgr.activeNoteId(), note2Id);
        EXPECT_EQ(doc.text(), std::string("Second Note\nDraft body — café\nUnsaved line"));

        // Save, then delete note2 and confirm fallback to note1
        EXPECT_TRUE(mgr.saveCurrentNote(doc));
        bool activeChanged = false;
        EXPECT_TRUE(mgr.deleteNote(note2Id, doc, activeChanged));
        EXPECT_TRUE(activeChanged);
        EXPECT_EQ(mgr.notes().size(), size_t{1});
        EXPECT_EQ(mgr.activeNoteId(), note1Id);
        EXPECT_EQ(doc.derivedTitle(), std::string("First Note"));
    }

    std::filesystem::remove_all(dir);
}
