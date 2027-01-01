#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace notepad::utf8 {

constexpr bool isContinuation(uint8_t byte) noexcept {
    return (byte & 0xC0u) == 0x80u;
}

// Decodes one UTF-8 codepoint starting at `pos` and advances `pos`.
// Invalid byte sequences return U+FFFD and advance by one byte.
uint32_t decodeNext(std::string_view text, size_t& pos) noexcept;

// Appends a Unicode scalar value encoded as UTF-8.
void appendCodepoint(std::string& out, uint32_t cp);

// Clamps and snaps a byte offset backwards to a valid UTF-8 codepoint boundary.
size_t snapToBoundary(std::string_view text, size_t bytePos) noexcept;

// Returns the byte offset of the previous / next UTF-8 codepoint boundary.
size_t prevCharBoundary(std::string_view text, size_t bytePos) noexcept;
size_t nextCharBoundary(std::string_view text, size_t bytePos) noexcept;

// Counts Unicode codepoints in UTF-8 text.
size_t codepointCount(std::string_view text) noexcept;

// Counts words separated by Unicode/ASCII whitespace.
size_t wordCount(std::string_view text) noexcept;

// Converts UTF-8 byte offsets <-> UTF-16 code-unit offsets (for Android InputConnection).
size_t byteToUtf16Offset(std::string_view text, size_t bytePos) noexcept;
size_t utf16ToByteOffset(std::string_view text, size_t utf16Pos) noexcept;

// Steps backward/forward by `count` UTF-16 code units safely snapped to UTF-8 boundaries.
size_t stepUtf16(std::string_view text, size_t bytePos, int64_t deltaUtf16) noexcept;

// Steps backward/forward by `count` Unicode codepoints.
size_t stepCodepoints(std::string_view text, size_t bytePos, int64_t deltaCodepoints) noexcept;

// Word & line boundary helpers.
bool isWhitespace(uint32_t cp) noexcept;
bool isWordChar(uint32_t cp) noexcept;
size_t findPrevWordBoundary(std::string_view text, size_t bytePos) noexcept;
size_t findNextWordBoundary(std::string_view text, size_t bytePos) noexcept;
size_t findWordStart(std::string_view text, size_t bytePos) noexcept;
size_t findWordEnd(std::string_view text, size_t bytePos) noexcept;

// Converts CRLF / CR line endings to LF.
std::string normalizeLineEndings(std::string_view text);

// Formats an unsigned integer with thousands separators (e.g., 1248 -> "1,248").
std::string formatWithCommas(size_t value);

} // namespace notepad::utf8
