#include "storage/NoteManager.hpp"

#include "editor/Utf8.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <sstream>

namespace notepad {

namespace {

void skipWhitespace(std::string_view s, size_t& pos) noexcept {
    while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
        ++pos;
    }
}

bool consumeChar(std::string_view s, size_t& pos, char expected) noexcept {
    skipWhitespace(s, pos);
    if (pos < s.size() && s[pos] == expected) {
        ++pos;
        return true;
    }
    return false;
}

bool parseUint64(std::string_view s, size_t& pos, uint64_t& out) noexcept {
    skipWhitespace(s, pos);
    const size_t start = pos;
    uint64_t val = 0;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
        val = val * 10 + static_cast<uint64_t>(s[pos] - '0');
        ++pos;
    }
    if (pos == start) {
        return false;
    }
    out = val;
    return true;
}

bool parseDouble(std::string_view s, size_t& pos, double& out) noexcept {
    skipWhitespace(s, pos);
    const size_t start = pos;
    if (pos < s.size() && (s[pos] == '-' || s[pos] == '+')) {
        ++pos;
    }
    bool sawDigit = false;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
        sawDigit = true;
        ++pos;
    }
    if (pos < s.size() && s[pos] == '.') {
        ++pos;
        while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
            sawDigit = true;
            ++pos;
        }
    }
    if (!sawDigit) {
        return false;
    }
    std::string num(s.substr(start, pos - start));
    out = std::strtod(num.c_str(), nullptr);
    return true;
}

bool parseBool(std::string_view s, size_t& pos, bool& out) noexcept {
    skipWhitespace(s, pos);
    if (s.substr(pos, 4) == "true") {
        pos += 4;
        out = true;
        return true;
    }
    if (s.substr(pos, 5) == "false") {
        pos += 5;
        out = false;
        return true;
    }
    return false;
}

void skipJsonValue(std::string_view s, size_t& pos) noexcept {
    skipWhitespace(s, pos);
    if (pos >= s.size()) return;
    if (s[pos] == '"') {
        std::string dummy;
        FileStorage::jsonUnescape(s, pos, dummy);
        return;
    }
    if (s[pos] == '{' || s[pos] == '[') {
        const char open = s[pos++];
        const char close = (open == '{') ? '}' : ']';
        int depth = 1;
        while (pos < s.size() && depth > 0) {
            if (s[pos] == '"') {
                std::string dummy;
                FileStorage::jsonUnescape(s, pos, dummy);
            } else if (s[pos] == open) {
                ++depth;
                ++pos;
            } else if (s[pos] == close) {
                --depth;
                ++pos;
            } else {
                ++pos;
            }
        }
        return;
    }
    while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']') {
        ++pos;
    }
}

} // namespace

NoteManager::NoteManager(FileStorage storage) : storage_(std::move(storage)) {}

uint64_t NoteManager::nowUnixMs() noexcept {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

bool NoteManager::initialize() {
    if (!storage_.ensureDirectories()) {
        return false;
    }
    loadIndex();
    loadState();
    return true;
}

bool NoteManager::activeNoteExistsOnDisk() const noexcept {
    return !activeNoteId_.empty() && findMeta(activeNoteId_) != nullptr;
}

const NoteMeta* NoteManager::findMeta(std::string_view noteId) const noexcept {
    for (const auto& meta : notes_) {
        if (meta.id == noteId) {
            return &meta;
        }
    }
    return nullptr;
}

std::string NoteManager::generateNoteId() const {
    const uint64_t ts = nowUnixMs();
    for (uint32_t seq = 0; seq < 10000; ++seq) {
        std::string candidate = "note_" + std::to_string(ts);
        if (seq > 0) {
            candidate.push_back('_');
            candidate.append(std::to_string(seq));
        }
        if (findMeta(candidate) == nullptr &&
            !FileStorage::fileExists(storage_.noteFilePath(candidate))) {
            return candidate;
        }
    }
    return "note_" + std::to_string(ts) + "_x";
}

void NoteManager::sortNotesByRecent() {
    std::sort(notes_.begin(), notes_.end(), [](const NoteMeta& a, const NoteMeta& b) {
        if (a.updatedAtMs != b.updatedAtMs) {
            return a.updatedAtMs > b.updatedAtMs;
        }
        return a.id > b.id;
    });
}

void NoteManager::newNote(Document& doc) {
    activeNoteId_.clear();
    state_.lastNoteId.clear();
    state_.hasUnsavedDraft = false;
    state_.caretByte = 0;
    state_.scrollY = 0.0f;
    doc.clearDocument();
    FileStorage::removeFile(storage_.draftFilePath());
}

bool NoteManager::saveCurrentNote(Document& doc) {
    if (!storage_.ensureDirectories()) {
        return false;
    }
    if (activeNoteId_.empty()) {
        activeNoteId_ = generateNoteId();
    }
    const std::string path = storage_.noteFilePath(activeNoteId_);
    if (!FileStorage::writeAtomic(path, doc.text())) {
        return false;
    }

    doc.markSaved();

    NoteMeta meta;
    meta.id = activeNoteId_;
    meta.title = doc.derivedTitle();
    meta.preview = doc.derivedPreview();
    meta.updatedAtMs = nowUnixMs();
    meta.charCount = doc.charCount();
    meta.wordCount = doc.wordCount();

    bool updated = false;
    for (auto& existing : notes_) {
        if (existing.id == activeNoteId_) {
            existing = std::move(meta);
            updated = true;
            break;
        }
    }
    if (!updated) {
        notes_.push_back(std::move(meta));
    }
    sortNotesByRecent();

    state_.lastNoteId = activeNoteId_;
    state_.hasUnsavedDraft = false;
    state_.caretByte = doc.caret();
    FileStorage::removeFile(storage_.draftFilePath());

    if (!saveIndex()) {
        return false;
    }
    return saveSessionState(doc, state_.themeMode, state_.scrollY);
}

bool NoteManager::openNote(std::string_view noteId, Document& doc) {
    if (!FileStorage::isSafeId(noteId)) {
        return false;
    }
    std::string content;
    if (!FileStorage::readAll(storage_.noteFilePath(noteId), content)) {
        return false;
    }
    activeNoteId_ = std::string(noteId);
    state_.lastNoteId = activeNoteId_;
    state_.hasUnsavedDraft = false;
    state_.caretByte = 0;
    state_.scrollY = 0.0f;
    FileStorage::removeFile(storage_.draftFilePath());
    doc.loadContent(content, false);
    return true;
}

bool NoteManager::deleteNote(std::string_view noteId, Document& doc, bool& activeChanged) {
    activeChanged = false;
    if (!FileStorage::isSafeId(noteId)) {
        return false;
    }
    if (!FileStorage::removeFile(storage_.noteFilePath(noteId))) {
        return false;
    }

    notes_.erase(
        std::remove_if(notes_.begin(), notes_.end(),
                       [noteId](const NoteMeta& m) { return m.id == noteId; }),
        notes_.end());
    saveIndex();

    if (activeNoteId_ == noteId) {
        activeChanged = true;
        if (!notes_.empty()) {
            openNote(notes_.front().id, doc);
        } else {
            newNote(doc);
        }
        saveSessionState(doc, state_.themeMode, state_.scrollY);
    }
    return true;
}

bool NoteManager::saveSessionState(const Document& doc, ThemeMode themeMode, float scrollY) {
    if (!storage_.ensureDirectories()) {
        return false;
    }
    state_.lastNoteId = activeNoteId_;
    state_.themeMode = themeMode;
    state_.caretByte = doc.caret();
    state_.scrollY = scrollY;
    state_.hasUnsavedDraft = doc.isModified();

    if (state_.hasUnsavedDraft) {
        if (!FileStorage::writeAtomic(storage_.draftFilePath(), doc.text())) {
            return false;
        }
    } else {
        FileStorage::removeFile(storage_.draftFilePath());
    }

    std::string json;
    json.reserve(256);
    json.append("{\n");
    json.append("  \"lastNoteId\": ");
    json.append(FileStorage::jsonEscape(state_.lastNoteId));
    json.append(",\n  \"theme\": ");
    json.append(FileStorage::jsonEscape(state_.themeMode == ThemeMode::Dark ? "dark" : "light"));
    json.append(",\n  \"caretByte\": ");
    json.append(std::to_string(state_.caretByte));
    json.append(",\n  \"scrollY\": ");
    json.append(std::to_string(static_cast<double>(state_.scrollY)));
    json.append(",\n  \"hasUnsavedDraft\": ");
    json.append(state_.hasUnsavedDraft ? "true" : "false");
    json.append("\n}\n");

    return FileStorage::writeAtomic(storage_.stateFilePath(), json);
}

bool NoteManager::restoreLastDocument(Document& doc) {
    if (state_.hasUnsavedDraft && FileStorage::fileExists(storage_.draftFilePath())) {
        std::string draftContent;
        if (FileStorage::readAll(storage_.draftFilePath(), draftContent)) {
            activeNoteId_ = state_.lastNoteId;
            doc.loadContent(draftContent, true);
            doc.setCaret(std::min(state_.caretByte, doc.text().size()), false, false);
            return true;
        }
    }

    if (!state_.lastNoteId.empty() && openNote(state_.lastNoteId, doc)) {
        doc.setCaret(std::min(state_.caretByte, doc.text().size()), false, false);
        return true;
    }

    if (!notes_.empty() && openNote(notes_.front().id, doc)) {
        return true;
    }

    newNote(doc);
    return false;
}

bool NoteManager::saveIndex() const {
    std::string json;
    json.reserve(notes_.size() * 192 + 32);
    json.append("{\n  \"notes\": [\n");
    for (size_t i = 0; i < notes_.size(); ++i) {
        const auto& m = notes_[i];
        json.append("    {\n");
        json.append("      \"id\": ");
        json.append(FileStorage::jsonEscape(m.id));
        json.append(",\n      \"title\": ");
        json.append(FileStorage::jsonEscape(m.title));
        json.append(",\n      \"preview\": ");
        json.append(FileStorage::jsonEscape(m.preview));
        json.append(",\n      \"updatedAtMs\": ");
        json.append(std::to_string(m.updatedAtMs));
        json.append(",\n      \"charCount\": ");
        json.append(std::to_string(m.charCount));
        json.append(",\n      \"wordCount\": ");
        json.append(std::to_string(m.wordCount));
        json.append("\n    }");
        if (i + 1 < notes_.size()) {
            json.push_back(',');
        }
        json.push_back('\n');
    }
    json.append("  ]\n}\n");
    return FileStorage::writeAtomic(storage_.indexFilePath(), json);
}

bool NoteManager::loadIndex() {
    notes_.clear();
    std::string data;
    if (!FileStorage::readAll(storage_.indexFilePath(), data)) {
        return false;
    }

    size_t pos = 0;
    if (!consumeChar(data, pos, '{')) {
        return false;
    }

    while (pos < data.size()) {
        skipWhitespace(data, pos);
        if (pos < data.size() && data[pos] == '}') {
            break;
        }
        std::string key;
        if (!FileStorage::jsonUnescape(data, pos, key) || !consumeChar(data, pos, ':')) {
            return false;
        }
        if (key == "notes") {
            if (!consumeChar(data, pos, '[')) {
                return false;
            }
            while (pos < data.size()) {
                skipWhitespace(data, pos);
                if (pos < data.size() && data[pos] == ']') {
                    ++pos;
                    break;
                }
                if (!consumeChar(data, pos, '{')) {
                    return false;
                }
                NoteMeta meta;
                while (pos < data.size()) {
                    skipWhitespace(data, pos);
                    if (pos < data.size() && data[pos] == '}') {
                        ++pos;
                        break;
                    }
                    std::string fkey;
                    if (!FileStorage::jsonUnescape(data, pos, fkey) || !consumeChar(data, pos, ':')) {
                        return false;
                    }
                    if (fkey == "id") {
                        skipWhitespace(data, pos);
                        FileStorage::jsonUnescape(data, pos, meta.id);
                    } else if (fkey == "title") {
                        skipWhitespace(data, pos);
                        FileStorage::jsonUnescape(data, pos, meta.title);
                    } else if (fkey == "preview") {
                        skipWhitespace(data, pos);
                        FileStorage::jsonUnescape(data, pos, meta.preview);
                    } else if (fkey == "updatedAtMs") {
                        parseUint64(data, pos, meta.updatedAtMs);
                    } else if (fkey == "charCount") {
                        uint64_t v = 0;
                        parseUint64(data, pos, v);
                        meta.charCount = static_cast<size_t>(v);
                    } else if (fkey == "wordCount") {
                        uint64_t v = 0;
                        parseUint64(data, pos, v);
                        meta.wordCount = static_cast<size_t>(v);
                    } else {
                        skipJsonValue(data, pos);
                    }
                    skipWhitespace(data, pos);
                    if (pos < data.size() && data[pos] == ',') {
                        ++pos;
                    }
                }
                if (FileStorage::isSafeId(meta.id) &&
                    FileStorage::fileExists(storage_.noteFilePath(meta.id))) {
                    notes_.push_back(std::move(meta));
                }
                skipWhitespace(data, pos);
                if (pos < data.size() && data[pos] == ',') {
                    ++pos;
                }
            }
        } else {
            skipJsonValue(data, pos);
        }
        skipWhitespace(data, pos);
        if (pos < data.size() && data[pos] == ',') {
            ++pos;
        }
    }

    sortNotesByRecent();
    return true;
}

bool NoteManager::loadState() {
    state_ = AppState{};
    std::string data;
    if (!FileStorage::readAll(storage_.stateFilePath(), data)) {
        return false;
    }

    size_t pos = 0;
    if (!consumeChar(data, pos, '{')) {
        return false;
    }

    while (pos < data.size()) {
        skipWhitespace(data, pos);
        if (pos < data.size() && data[pos] == '}') {
            break;
        }
        std::string key;
        if (!FileStorage::jsonUnescape(data, pos, key) || !consumeChar(data, pos, ':')) {
            return false;
        }
        if (key == "lastNoteId") {
            skipWhitespace(data, pos);
            FileStorage::jsonUnescape(data, pos, state_.lastNoteId);
        } else if (key == "theme") {
            std::string t;
            skipWhitespace(data, pos);
            FileStorage::jsonUnescape(data, pos, t);
            state_.themeMode = (t == "dark") ? ThemeMode::Dark : ThemeMode::Light;
        } else if (key == "caretByte") {
            uint64_t v = 0;
            parseUint64(data, pos, v);
            state_.caretByte = static_cast<size_t>(v);
        } else if (key == "scrollY") {
            double v = 0.0;
            parseDouble(data, pos, v);
            state_.scrollY = static_cast<float>(v);
        } else if (key == "hasUnsavedDraft") {
            parseBool(data, pos, state_.hasUnsavedDraft);
        } else {
            skipJsonValue(data, pos);
        }
        skipWhitespace(data, pos);
        if (pos < data.size() && data[pos] == ',') {
            ++pos;
        }
    }
    return true;
}

} // namespace notepad
