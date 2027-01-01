#include "storage/FileStorage.hpp"

#include "editor/Utf8.hpp"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace notepad {

namespace {

bool mkdirSingle(const std::string& dir) {
    if (dir.empty()) {
        return false;
    }
    struct stat st{};
    if (stat(dir.c_str(), &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    if (mkdir(dir.c_str(), 0700) == 0) {
        return true;
    }
    return errno == EEXIST;
}

bool mkdirRecursive(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    std::string cur;
    cur.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        cur.push_back(path[i]);
        if (path[i] == '/' && cur.size() > 1) {
            if (!mkdirSingle(cur)) {
                return false;
            }
        }
    }
    return mkdirSingle(cur);
}

int hexDigit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

bool parseHex4(std::string_view input, size_t pos, uint32_t& out) noexcept {
    if (pos + 4 > input.size()) {
        return false;
    }
    uint32_t val = 0;
    for (int i = 0; i < 4; ++i) {
        const int d = hexDigit(input[pos + static_cast<size_t>(i)]);
        if (d < 0) {
            return false;
        }
        val = (val << 4) | static_cast<uint32_t>(d);
    }
    out = val;
    return true;
}

} // namespace

FileStorage::FileStorage(std::string baseDir) : baseDir_(std::move(baseDir)) {
    while (baseDir_.size() > 1 && baseDir_.back() == '/') {
        baseDir_.pop_back();
    }
}

std::string FileStorage::notesDir() const {
    return baseDir_ + "/notes";
}

std::string FileStorage::noteFilePath(std::string_view noteId) const {
    if (!isSafeId(noteId)) {
        return {};
    }
    std::string path = notesDir();
    path.push_back('/');
    path.append(noteId);
    path.append(".txt");
    return path;
}

std::string FileStorage::indexFilePath() const {
    return notesDir() + "/index.json";
}

std::string FileStorage::stateFilePath() const {
    return baseDir_ + "/state.json";
}

std::string FileStorage::draftFilePath() const {
    return notesDir() + "/active_draft.txt";
}

bool FileStorage::ensureDirectories() const {
    return mkdirRecursive(baseDir_) && mkdirRecursive(notesDir());
}

bool FileStorage::isSafeId(std::string_view id) noexcept {
    if (id.empty() || id.size() > 64) {
        return false;
    }
    for (char c : id) {
        const bool ok = (c >= 'a' && c <= 'z') ||
                        (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') ||
                        c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool FileStorage::writeAtomic(const std::string& path, std::string_view data) {
    if (path.empty()) {
        return false;
    }
    const std::string tmpPath = path + ".tmp";
    const int fd = open(tmpPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        return false;
    }

    size_t written = 0;
    const size_t total = data.size();
    bool ok = true;
    while (written < total) {
        const ssize_t n = write(fd, data.data() + written, total - written);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            ok = false;
            break;
        }
        written += static_cast<size_t>(n);
    }

    if (ok && fsync(fd) != 0) {
        ok = false;
    }
    if (close(fd) != 0) {
        ok = false;
    }
    if (!ok) {
        unlink(tmpPath.c_str());
        return false;
    }
    if (rename(tmpPath.c_str(), path.c_str()) != 0) {
        unlink(tmpPath.c_str());
        return false;
    }
    return true;
}

bool FileStorage::readAll(const std::string& path, std::string& outData) {
    outData.clear();
    if (path.empty()) {
        return false;
    }
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        return false;
    }
    if (std::fseek(f, 0, SEEK_END) == 0) {
        const long size = std::ftell(f);
        if (size > 0) {
            outData.reserve(static_cast<size_t>(size));
        }
        std::fseek(f, 0, SEEK_SET);
    }
    char buf[4096];
    while (true) {
        const size_t n = std::fread(buf, 1, sizeof(buf), f);
        if (n > 0) {
            outData.append(buf, n);
        }
        if (n < sizeof(buf)) {
            if (std::ferror(f)) {
                std::fclose(f);
                outData.clear();
                return false;
            }
            break;
        }
    }
    std::fclose(f);
    return true;
}

bool FileStorage::removeFile(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    return unlink(path.c_str()) == 0 || errno == ENOENT;
}

bool FileStorage::fileExists(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::string FileStorage::jsonEscape(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 2);
    out.push_back('"');
    for (unsigned char c : input) {
        switch (c) {
            case '"':  out.append("\\\""); break;
            case '\\': out.append("\\\\"); break;
            case '\b': out.append("\\b");  break;
            case '\f': out.append("\\f");  break;
            case '\n': out.append("\\n");  break;
            case '\r': out.append("\\r");  break;
            case '\t': out.append("\\t");  break;
            default:
                if (c < 0x20u) {
                    char hex[8];
                    std::snprintf(hex, sizeof(hex), "\\u%04x", static_cast<unsigned>(c));
                    out.append(hex);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

bool FileStorage::jsonUnescape(std::string_view input, size_t& pos, std::string& out) {
    out.clear();
    if (pos >= input.size() || input[pos] != '"') {
        return false;
    }
    ++pos;
    while (pos < input.size()) {
        const char c = input[pos++];
        if (c == '"') {
            return true;
        }
        if (c == '\\') {
            if (pos >= input.size()) {
                return false;
            }
            const char esc = input[pos++];
            switch (esc) {
                case '"':  out.push_back('"');  break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/');  break;
                case 'b':  out.push_back('\b'); break;
                case 'f':  out.push_back('\f'); break;
                case 'n':  out.push_back('\n'); break;
                case 'r':  out.push_back('\r'); break;
                case 't':  out.push_back('\t'); break;
                case 'u': {
                    uint32_t cp = 0;
                    if (!parseHex4(input, pos, cp)) {
                        return false;
                    }
                    pos += 4;
                    if (cp >= 0xD800u && cp <= 0xDBFFu &&
                        pos + 6 <= input.size() && input[pos] == '\\' && input[pos + 1] == 'u') {
                        uint32_t low = 0;
                        if (parseHex4(input, pos + 2, low) && low >= 0xDC00u && low <= 0xDFFFu) {
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                            pos += 6;
                        }
                    }
                    utf8::appendCodepoint(out, cp);
                    break;
                }
                default:
                    return false;
            }
        } else {
            out.push_back(c);
        }
    }
    return false;
}

} // namespace notepad
