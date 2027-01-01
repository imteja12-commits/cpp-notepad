#include "editor/Document.hpp"
#include "test_framework.hpp"

using namespace notepad;

TEST_CASE(DocumentBasicEditingAndStats) {
    Document doc;
    EXPECT_TRUE(doc.empty());
    EXPECT_FALSE(doc.isModified());
    EXPECT_EQ(doc.lineCount(), size_t{1});

    doc.insertText("Hello world", true, false);
    EXPECT_TRUE(doc.isModified());
    EXPECT_EQ(doc.text(), std::string("Hello world"));
    EXPECT_EQ(doc.charCount(), size_t{11});
    EXPECT_EQ(doc.wordCount(), size_t{2});

    doc.insertText("\nSecond line — café", true, false);
    EXPECT_EQ(doc.lineCount(), size_t{2});
    EXPECT_EQ(doc.derivedTitle(), std::string("Hello world"));
    EXPECT_EQ(doc.derivedPreview(), std::string("Second line — café"));
    EXPECT_EQ(doc.wordCount(), size_t{6});
}

TEST_CASE(DocumentSelectionReplaceDelete) {
    Document doc;
    doc.loadContent("Alpha Beta Gamma", false);
    doc.setSelection(6, 10);
    EXPECT_TRUE(doc.hasSelection());
    EXPECT_EQ(doc.selectedText(), std::string_view("Beta"));

    doc.insertText("Delta", true, false);
    EXPECT_EQ(doc.text(), std::string("Alpha Delta Gamma"));
    EXPECT_FALSE(doc.hasSelection());

    doc.selectAll();
    EXPECT_EQ(doc.selectedText(), std::string_view("Alpha Delta Gamma"));
    EXPECT_TRUE(doc.deleteSelection());
    EXPECT_TRUE(doc.empty());
}

TEST_CASE(DocumentUndoRedoAndCursorRestore) {
    Document doc;
    doc.insertText("One ", true, false);
    doc.insertText("Two", true, false);
    doc.insertText(" Three", true, false);
    EXPECT_EQ(doc.text(), std::string("One Two Three"));

    EXPECT_TRUE(doc.undo());
    EXPECT_EQ(doc.text(), std::string("One Two"));
    EXPECT_TRUE(doc.undo());
    EXPECT_EQ(doc.text(), std::string("One "));
    EXPECT_TRUE(doc.redo());
    EXPECT_EQ(doc.text(), std::string("One Two"));

    // New mutation clears redo stack
    doc.insertText("!", true, false);
    EXPECT_FALSE(doc.canRedo());
    EXPECT_EQ(doc.text(), std::string("One Two!"));
}

TEST_CASE(DocumentImeComposingAndCommit) {
    Document doc;
    doc.loadContent("Hi ", false);
    doc.setCaret(3);

    // Simulate IME composing text replacement (e.g. Gboard / Japanese / Indic IME)
    doc.setComposingText("n", 1);
    EXPECT_TRUE(doc.hasComposing());
    EXPECT_EQ(doc.text(), std::string("Hi n"));

    doc.setComposingText("ni", 1);
    EXPECT_EQ(doc.text(), std::string("Hi ni"));

    doc.commitComposingOrText("नमस्ते", 1);
    EXPECT_FALSE(doc.hasComposing());
    EXPECT_EQ(doc.text(), std::string("Hi नमस्ते"));

    // Single undo should revert entire committed IME composition
    EXPECT_TRUE(doc.undo());
    EXPECT_EQ(doc.text(), std::string("Hi "));
}

TEST_CASE(DocumentImeDeleteSurroundingUtf16) {
    Document doc;
    doc.loadContent("A🚀B", false);
    doc.setCaret(doc.text().size());

    // Delete 'B' (1 UTF-16 unit before caret)
    EXPECT_TRUE(doc.deleteSurroundingUtf16(1, 0));
    EXPECT_EQ(doc.text(), std::string("A🚀"));

    // Delete rocket emoji (2 UTF-16 units before caret)
    EXPECT_TRUE(doc.deleteSurroundingUtf16(2, 0));
    EXPECT_EQ(doc.text(), std::string("A"));

    // Delete forward safe on empty tail
    EXPECT_FALSE(doc.deleteSurroundingUtf16(0, 5));
}

TEST_CASE(DocumentUnicodeBackspaceSafety) {
    Document doc;
    doc.insertText("é🚀", true, false);
    EXPECT_EQ(doc.charCount(), size_t{2});
    EXPECT_TRUE(doc.deleteBackward());
    EXPECT_EQ(doc.text(), std::string("é"));
    EXPECT_TRUE(doc.deleteBackward());
    EXPECT_TRUE(doc.empty());
    EXPECT_FALSE(doc.deleteBackward());
}
