package com.isha.cppnotepad;

import android.os.Bundle;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.CompletionInfo;
import android.view.inputmethod.CorrectionInfo;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.ExtractedText;
import android.view.inputmethod.ExtractedTextRequest;

/**
 * Minimal native IME bridge backing Android soft keyboards (Gboard, Samsung Keyboard, etc.)
 * directly against the C++17 Document state snapshot.
 *
 * No Android EditText UI is rendered; all text, selection, and composing underlines are drawn
 * in C++ via SDL_Renderer and SDL_ttf.
 */
public final class NotepadInputConnection extends BaseInputConnection {

    private static final Object SNAPSHOT_LOCK = new Object();
    private static String sText = "";
    private static int sSelStart = 0;
    private static int sSelEnd = 0;
    private static int sCompStart = -1;
    private static int sCompEnd = -1;

    private final NotepadActivity mActivity;
    private int mBatchDepth = 0;

    public NotepadInputConnection(View targetView, NotepadActivity activity) {
        super(targetView, true);
        mActivity = activity;
    }

    public static void updateSnapshot(String text, int selStart, int selEnd,
                                      int compStart, int compEnd) {
        final String safeText = (text != null) ? text : "";
        final int len = safeText.length();
        synchronized (SNAPSHOT_LOCK) {
            sText = safeText;
            sSelStart = clamp(selStart, 0, len);
            sSelEnd = clamp(selEnd, 0, len);
            if (compStart >= 0 && compEnd >= compStart && compEnd <= len) {
                sCompStart = compStart;
                sCompEnd = compEnd;
            } else {
                sCompStart = -1;
                sCompEnd = -1;
            }
        }
    }

    private static int clamp(int value, int min, int max) {
        return Math.max(min, Math.min(max, value));
    }

    private static int selMin() {
        return Math.min(sSelStart, sSelEnd);
    }

    private static int selMax() {
        return Math.max(sSelStart, sSelEnd);
    }

    private static void applyLocalComposing(String newText, int newCursorPos, boolean commit) {
        synchronized (SNAPSHOT_LOCK) {
            final String incoming = (newText != null) ? newText : "";
            int start;
            int end;
            if (sCompStart >= 0 && sCompEnd >= sCompStart && sCompEnd <= sText.length()) {
                start = sCompStart;
                end = sCompEnd;
            } else {
                start = clamp(selMin(), 0, sText.length());
                end = clamp(selMax(), start, sText.length());
            }
            sText = sText.substring(0, start) + incoming + sText.substring(end);
            int insertedEnd = start + incoming.length();
            int cursor = (newCursorPos > 0)
                    ? clamp(insertedEnd + (newCursorPos - 1), 0, sText.length())
                    : clamp(start + newCursorPos, 0, sText.length());
            sSelStart = cursor;
            sSelEnd = cursor;
            if (commit || incoming.isEmpty()) {
                sCompStart = -1;
                sCompEnd = -1;
            } else {
                sCompStart = start;
                sCompEnd = insertedEnd;
            }
        }
    }

    @Override
    public boolean beginBatchEdit() {
        ++mBatchDepth;
        return true;
    }

    @Override
    public boolean endBatchEdit() {
        if (mBatchDepth > 0) {
            --mBatchDepth;
        }
        return mBatchDepth > 0;
    }

    @Override
    public boolean commitText(CharSequence text, int newCursorPosition) {
        final String s = (text != null) ? text.toString() : "";
        applyLocalComposing(s, newCursorPosition, true);
        nativeImeCommitText(s, newCursorPosition);
        return true;
    }

    @Override
    public boolean setComposingText(CharSequence text, int newCursorPosition) {
        final String s = (text != null) ? text.toString() : "";
        applyLocalComposing(s, newCursorPosition, false);
        nativeImeSetComposingText(s, newCursorPosition);
        return true;
    }

    @Override
    public boolean setComposingRegion(int start, int end) {
        synchronized (SNAPSHOT_LOCK) {
            int len = sText.length();
            int a = clamp(Math.min(start, end), 0, len);
            int b = clamp(Math.max(start, end), a, len);
            sCompStart = a;
            sCompEnd = b;
        }
        return true;
    }

    @Override
    public boolean finishComposingText() {
        synchronized (SNAPSHOT_LOCK) {
            sCompStart = -1;
            sCompEnd = -1;
        }
        nativeImeFinishComposingText();
        return true;
    }

    @Override
    public boolean deleteSurroundingText(int beforeLength, int afterLength) {
        if (beforeLength < 0 || afterLength < 0) {
            return false;
        }
        synchronized (SNAPSHOT_LOCK) {
            int s = clamp(selMin(), 0, sText.length());
            int e = clamp(selMax(), s, sText.length());
            int delStart = clamp(s - beforeLength, 0, s);
            int delEnd = clamp(e + afterLength, e, sText.length());
            if (s == e) {
                sText = sText.substring(0, delStart) + sText.substring(delEnd);
                sSelStart = delStart;
                sSelEnd = delStart;
            } else {
                String kept = sText.substring(s, e);
                sText = sText.substring(0, delStart) + kept + sText.substring(delEnd);
                sSelStart = delStart;
                sSelEnd = delStart + kept.length();
            }
            sCompStart = -1;
            sCompEnd = -1;
        }
        nativeImeDeleteSurroundingText(beforeLength, afterLength);
        return true;
    }

    @Override
    public boolean deleteSurroundingTextInCodePoints(int beforeLength, int afterLength) {
        if (beforeLength < 0 || afterLength < 0) {
            return false;
        }
        nativeImeDeleteSurroundingCodePoints(beforeLength, afterLength);
        return true;
    }

    @Override
    public boolean setSelection(int start, int end) {
        synchronized (SNAPSHOT_LOCK) {
            int len = sText.length();
            sSelStart = clamp(start, 0, len);
            sSelEnd = clamp(end, 0, len);
        }
        nativeImeSetSelection(start, end);
        return true;
    }

    @Override
    public CharSequence getTextBeforeCursor(int n, int flags) {
        if (n <= 0) {
            return "";
        }
        synchronized (SNAPSHOT_LOCK) {
            int end = clamp(selMin(), 0, sText.length());
            int start = Math.max(0, end - n);
            return sText.substring(start, end);
        }
    }

    @Override
    public CharSequence getTextAfterCursor(int n, int flags) {
        if (n <= 0) {
            return "";
        }
        synchronized (SNAPSHOT_LOCK) {
            int start = clamp(selMax(), 0, sText.length());
            int end = Math.min(sText.length(), start + n);
            return sText.substring(start, end);
        }
    }

    @Override
    public CharSequence getSelectedText(int flags) {
        synchronized (SNAPSHOT_LOCK) {
            int s = clamp(selMin(), 0, sText.length());
            int e = clamp(selMax(), s, sText.length());
            if (s == e) {
                return null;
            }
            return sText.substring(s, e);
        }
    }

    @Override
    public ExtractedText getExtractedText(ExtractedTextRequest request, int flags) {
        ExtractedText et = new ExtractedText();
        synchronized (SNAPSHOT_LOCK) {
            et.text = sText;
            et.startOffset = 0;
            et.selectionStart = sSelStart;
            et.selectionEnd = sSelEnd;
            et.partialStartOffset = -1;
            et.partialEndOffset = -1;
            et.flags = 0;
        }
        return et;
    }

    @Override
    public boolean performEditorAction(int editorAction) {
        if (editorAction == EditorInfo.IME_ACTION_UNSPECIFIED ||
                editorAction == EditorInfo.IME_ACTION_NONE) {
            commitText("\n", 1);
            return true;
        }
        mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_ENTER, false);
        return true;
    }

    @Override
    public boolean performContextMenuAction(int id) {
        switch (id) {
            case android.R.id.selectAll:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_SELECT_ALL, false);
                return true;
            case android.R.id.copy:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_COPY, false);
                return true;
            case android.R.id.cut:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_CUT, false);
                return true;
            case android.R.id.paste:
            case android.R.id.pasteAsPlainText:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_PASTE, false);
                return true;
            case android.R.id.undo:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_UNDO, false);
                return true;
            case android.R.id.redo:
                mActivity.sendImeKeyAction(NotepadActivity.KEY_ACTION_REDO, false);
                return true;
            default:
                return false;
        }
    }

    @Override
    public boolean sendKeyEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            return mActivity.handleImeOrHardwareKey(event, this);
        }
        return true;
    }

    @Override
    public boolean commitCompletion(CompletionInfo text) {
        if (text != null && text.getText() != null) {
            return commitText(text.getText(), 1);
        }
        return false;
    }

    @Override
    public boolean commitCorrection(CorrectionInfo correctionInfo) {
        return true;
    }

    @Override
    public void closeConnection() {
        super.closeConnection();
    }

    public static native void nativeImeCommitText(String text, int newCursorPosition);
    public static native void nativeImeSetComposingText(String text, int newCursorPosition);
    public static native void nativeImeFinishComposingText();
    public static native void nativeImeDeleteSurroundingText(int beforeLength, int afterLength);
    public static native void nativeImeDeleteSurroundingCodePoints(int beforeLength, int afterLength);
    public static native void nativeImeSetSelection(int start, int end);
}
