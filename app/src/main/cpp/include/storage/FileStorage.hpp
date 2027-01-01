#pragma once

#include <string>
#include <string_view>

namespace notepad {

class FileStorage {
public:
    explicit FileStorage(std::string baseDir);

    const std::string& baseDir() const noexcept { return baseDir_; }
    std::string notesDir() const;
    std::string noteFilePath(std::string_view noteId) const;
    std::string indexFilePath() const;
    std::string stateFilePath() const;
    std::string draftFilePath() const;

    bool ensureDirectories() const;

    // Atomic file write via temp file + fsync + rename.
    static bool writeAtomic(const std::string& path, std::string_view data);
    static bool readAll(const std::string& path, std::string& outData);
    static bool removeFile(const std::string& path);
    static bool fileExists(const std::string& path);

    // Sanitizes an ID so it cannot traverse directories.
    static bool isSafeId(std::string_view id) noexcept;

    // Minimal strict JSON string escape/unescape helpers.
    static std::string jsonEscape(std::string_view input);
    static bool jsonUnescape(std::string_view input, size_t& pos, std::string& out);

private:
    std::string baseDir_;
};

} // namespace notepad
