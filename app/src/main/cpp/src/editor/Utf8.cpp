#include "editor/Utf8.hpp"

#include <algorithm>

namespace notepad::utf8 {

uint32_t decodeNext(std::string_view text, size_t& pos) noexcept {
    if (pos >= text.size()) {
        return 0;
    }
    const uint8_t b0 = static_cast<uint8_t>(text[pos]);
    if (b0 < 0x80u) {
        ++pos;
        return b0;
    }
    if ((b0 & 0xE0u) == 0xC0u && pos + 1 < text.size()) {
        const uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        if (isContinuation(b1)) {
            const uint32_t cp = ((static_cast<uint32_t>(b0 & 0x1Fu)) << 6) | (b1 & 0x3Fu);
            if (cp >= 0x80u) {
                pos += 2;
                return cp;
            }
        }
    } else if ((b0 & 0xF0u) == 0xE0u && pos + 2 < text.size()) {
        const uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        const uint8_t b2 = static_cast<uint8_t>(text[pos + 2]);
        if (isContinuation(b1) && isContinuation(b2)) {
            const uint32_t cp = ((static_cast<uint32_t>(b0 & 0x0Fu)) << 12) |
                                ((static_cast<uint32_t>(b1 & 0x3Fu)) << 6) |
                                (b2 & 0x3Fu);
            if (cp >= 0x800u && !(cp >= 0xD800u && cp <= 0xDFFFu)) {
                pos += 3;
                return cp;
            }
        }
    } else if ((b0 & 0xF8u) == 0xF0u && pos + 3 < text.size()) {
        const uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        const uint8_t b2 = static_cast<uint8_t>(text[pos + 2]);
        const uint8_t b3 = static_cast<uint8_t>(text[pos + 3]);
        if (isContinuation(b1) && isContinuation(b2) && isContinuation(b3)) {
            const uint32_t cp = ((static_cast<uint32_t>(b0 & 0x07u)) << 18) |
                                ((static_cast<uint32_t>(b1 & 0x3Fu)) << 12) |
                                ((static_cast<uint32_t>(b2 & 0x3Fu)) << 6) |
                                (b3 & 0x3Fu);
            if (cp >= 0x10000u && cp <= 0x10FFFFu) {
                pos += 4;
                return cp;
            }
        }
    }
    ++pos;
    return 0xFFFDu;
}

void appendCodepoint(std::string& out, uint32_t cp) {
    if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        cp = 0xFFFDu;
    }
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

size_t snapToBoundary(std::string_view text, size_t bytePos) noexcept {
    if (bytePos >= text.size()) {
        return text.size();
    }
    while (bytePos > 0 && isContinuation(static_cast<uint8_t>(text[bytePos]))) {
        --bytePos;
    }
    return bytePos;
}

size_t prevCharBoundary(std::string_view text, size_t bytePos) noexcept {
    bytePos = snapToBoundary(text, bytePos);
    if (bytePos == 0) {
        return 0;
    }
    --bytePos;
    while (bytePos > 0 && isContinuation(static_cast<uint8_t>(text[bytePos]))) {
        --bytePos;
    }
    return bytePos;
}

size_t nextCharBoundary(std::string_view text, size_t bytePos) noexcept {
    bytePos = snapToBoundary(text, bytePos);
    if (bytePos >= text.size()) {
        return text.size();
    }
    decodeNext(text, bytePos);
    return bytePos;
}

size_t codepointCount(std::string_view text) noexcept {
    size_t pos = 0;
    size_t count = 0;
    while (pos < text.size()) {
        decodeNext(text, pos);
        ++count;
    }
    return count;
}

bool isWhitespace(uint32_t cp) noexcept {
    switch (cp) {
        case ' ':
        case '\t':
        case '\n':
        case '\r':
        case '\v':
        case '\f':
        case 0x00A0u: // NBSP
        case 0x1680u:
        case 0x2028u:
        case 0x2029u:
        case 0x202Fu:
        case 0x205Fu:
        case 0x3000u:
            return true;
        default:
            return (cp >= 0x2000u && cp <= 0x200Au);
    }
}

bool isWordChar(uint32_t cp) noexcept {
    if (cp < 0x80u) {
        return (cp >= 'a' && cp <= 'z') ||
               (cp >= 'A' && cp <= 'Z') ||
               (cp >= '0' && cp <= '9') ||
               cp == '_' || cp == '\'';
    }
    // Treat non-ASCII printable characters (excluding whitespace and common punctuation) as word chars.
    if (isWhitespace(cp)) {
        return false;
    }
    if (cp >= 0x2000u && cp <= 0x206Fu) {
        return false;
    }
    return true;
}

size_t wordCount(std::string_view text) noexcept {
    size_t pos = 0;
    size_t words = 0;
    bool inWord = false;
    while (pos < text.size()) {
        const uint32_t cp = decodeNext(text, pos);
        const bool ws = isWhitespace(cp);
        if (!ws && !inWord) {
            ++words;
            inWord = true;
        } else if (ws) {
            inWord = false;
        }
    }
    return words;
}

size_t byteToUtf16Offset(std::string_view text, size_t bytePos) noexcept {
    const size_t target = std::min(bytePos, text.size());
    size_t pos = 0;
    size_t units = 0;
    while (pos < target) {
        const uint32_t cp = decodeNext(text, pos);
        units += (cp >= 0x10000u) ? 2u : 1u;
    }
    return units;
}

size_t utf16ToByteOffset(std::string_view text, size_t utf16Pos) noexcept {
    size_t pos = 0;
    size_t units = 0;
    while (pos < text.size() && units < utf16Pos) {
        const size_t prev = pos;
        const uint32_t cp = decodeNext(text, pos);
        const size_t width = (cp >= 0x10000u) ? 2u : 1u;
        if (units + width > utf16Pos) {
            return prev;
        }
        units += width;
    }
    return pos;
}

size_t stepUtf16(std::string_view text, size_t bytePos, int64_t deltaUtf16) noexcept {
    const size_t current = byteToUtf16Offset(text, bytePos);
    if (deltaUtf16 < 0) {
        const uint64_t mag = static_cast<uint64_t>(-deltaUtf16);
        const size_t target = (mag >= current) ? 0u : (current - static_cast<size_t>(mag));
        return utf16ToByteOffset(text, target);
    }
    return utf16ToByteOffset(text, current + static_cast<size_t>(deltaUtf16));
}

size_t stepCodepoints(std::string_view text, size_t bytePos, int64_t deltaCodepoints) noexcept {
    size_t pos = snapToBoundary(text, bytePos);
    if (deltaCodepoints < 0) {
        for (int64_t i = 0; i > deltaCodepoints && pos > 0; --i) {
            pos = prevCharBoundary(text, pos);
        }
    } else {
        for (int64_t i = 0; i < deltaCodepoints && pos < text.size(); ++i) {
            pos = nextCharBoundary(text, pos);
        }
    }
    return pos;
}

size_t findPrevWordBoundary(std::string_view text, size_t bytePos) noexcept {
    size_t pos = snapToBoundary(text, bytePos);
    while (pos > 0) {
        size_t p = prevCharBoundary(text, pos);
        size_t tmp = p;
        const uint32_t cp = decodeNext(text, tmp);
        if (!isWhitespace(cp)) {
            break;
        }
        pos = p;
    }
    while (pos > 0) {
        size_t p = prevCharBoundary(text, pos);
        size_t tmp = p;
        const uint32_t cp = decodeNext(text, tmp);
        if (isWhitespace(cp) || !isWordChar(cp)) {
            break;
        }
        pos = p;
    }
    return pos;
}

size_t findNextWordBoundary(std::string_view text, size_t bytePos) noexcept {
    size_t pos = snapToBoundary(text, bytePos);
    while (pos < text.size()) {
        size_t next = pos;
        const uint32_t cp = decodeNext(text, next);
        if (!isWordChar(cp)) {
            break;
        }
        pos = next;
    }
    while (pos < text.size()) {
        size_t next = pos;
        const uint32_t cp = decodeNext(text, next);
        if (!isWhitespace(cp)) {
            break;
        }
        pos = next;
    }
    return pos;
}

size_t findWordStart(std::string_view text, size_t bytePos) noexcept {
    size_t pos = snapToBoundary(text, bytePos);
    if (pos == 0 || text.empty()) {
        return 0;
    }
    while (pos > 0) {
        size_t p = prevCharBoundary(text, pos);
        size_t tmp = p;
        const uint32_t cp = decodeNext(text, tmp);
        if (!isWordChar(cp)) {
            break;
        }
        pos = p;
    }
    return pos;
}

size_t findWordEnd(std::string_view text, size_t bytePos) noexcept {
    size_t pos = snapToBoundary(text, bytePos);
    while (pos < text.size()) {
        size_t next = pos;
        const uint32_t cp = decodeNext(text, next);
        if (!isWordChar(cp)) {
            break;
        }
        pos = next;
    }
    return pos;
}

std::string normalizeLineEndings(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out.push_back('\n');
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++i;
            }
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

std::string formatWithCommas(size_t value) {
    std::string raw = std::to_string(value);
    if (raw.size() <= 3) {
        return raw;
    }
    std::string out;
    out.reserve(raw.size() + raw.size() / 3);
    const size_t n = raw.size();
    for (size_t i = 0; i < n; ++i) {
        if (i > 0 && ((n - i) % 3) == 0) {
            out.push_back(',');
        }
        out.push_back(raw[i]);
    }
    return out;
}

} // namespace notepad::utf8
