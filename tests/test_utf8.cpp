#include "editor/Utf8.hpp"
#include "test_framework.hpp"

#include <string>

using namespace notepad;

TEST_CASE(Utf8CodepointAndWordCounts) {
    EXPECT_EQ(utf8::codepointCount(""), size_t{0});
    EXPECT_EQ(utf8::wordCount(""), size_t{0});
    EXPECT_EQ(utf8::wordCount("   \n\t  "), size_t{0});

    // ASCII + multi-byte UTF-8 (accented Latin, Devanagari, Greek, supplementary plane symbol)
    const std::string text = "Café नमस्ते αβγ 🚀";
    EXPECT_EQ(utf8::wordCount(text), size_t{4});
    EXPECT_EQ(utf8::codepointCount("Café"), size_t{4});
    EXPECT_EQ(utf8::codepointCount("🚀"), size_t{1});
}

TEST_CASE(Utf8ToUtf16SurrogateMapping) {
    // "A🚀B" -> UTF-8 bytes: A(1) + rocket(4) + B(1) = 6; UTF-16 units: 1 + 2 + 1 = 4
    const std::string s = "A🚀B";
    EXPECT_EQ(utf8::byteToUtf16Offset(s, 0), size_t{0});
    EXPECT_EQ(utf8::byteToUtf16Offset(s, 1), size_t{1});
    EXPECT_EQ(utf8::byteToUtf16Offset(s, 5), size_t{3});
    EXPECT_EQ(utf8::byteToUtf16Offset(s, 6), size_t{4});

    EXPECT_EQ(utf8::utf16ToByteOffset(s, 0), size_t{0});
    EXPECT_EQ(utf8::utf16ToByteOffset(s, 1), size_t{1});
    // Mid-surrogate snaps safely to start of rocket
    EXPECT_EQ(utf8::utf16ToByteOffset(s, 2), size_t{1});
    EXPECT_EQ(utf8::utf16ToByteOffset(s, 3), size_t{5});
    EXPECT_EQ(utf8::utf16ToByteOffset(s, 4), size_t{6});
}

TEST_CASE(Utf8BoundarySnappingAndLineEndings) {
    const std::string s = "é"; // 2 bytes
    EXPECT_EQ(utf8::snapToBoundary(s, 1), size_t{0});
    EXPECT_EQ(utf8::prevCharBoundary(s, 2), size_t{0});
    EXPECT_EQ(utf8::nextCharBoundary(s, 0), size_t{2});

    EXPECT_EQ(utf8::normalizeLineEndings("a\r\nb\rc\nd"), std::string("a\nb\nc\nd"));
    EXPECT_EQ(utf8::formatWithCommas(0), std::string("0"));
    EXPECT_EQ(utf8::formatWithCommas(999), std::string("999"));
    EXPECT_EQ(utf8::formatWithCommas(1248), std::string("1,248"));
    EXPECT_EQ(utf8::formatWithCommas(1234567), std::string("1,234,567"));
}

TEST_CASE(Utf8WordBoundaries) {
    const std::string s = "hello world, C++";
    EXPECT_EQ(utf8::findWordStart(s, 2), size_t{0});
    EXPECT_EQ(utf8::findWordEnd(s, 2), size_t{5});
    EXPECT_EQ(utf8::findPrevWordBoundary(s, 11), size_t{6});
}
