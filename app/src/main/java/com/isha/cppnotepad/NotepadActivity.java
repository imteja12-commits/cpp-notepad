package com.isha.cppnotepad;

import android.content.Context;
import android.graphics.Color;
import android.graphics.Insets;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.view.DisplayCutout;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

import org.libsdl.app.SDLActivity;

/**
 * Minimal SDLActivity host for C++ Notepad.
 *
 * Strictly platform integration only:
 *  - Loads libSDL2.so, libSDL2_ttf.so, and libcpp_notepad.so
 *  - Reports system bar, display cutout, and IME keyboard insets to C++
 *  - Hosts a non-visual IME bridge view for full Android soft keyboard integration
 *  - Synchronizes status/navigation bar icon brightness with the C++ theme
 */
public class NotepadActivity extends SDLActivity {

    // Matches notepad::ImeKeyAction in PlatformBridge.hpp
    public static final int KEY_ACTION_BACKSPACE = 0;
    public static final int KEY_ACTION_FORWARD_DELETE = 1;
    public static final int KEY_ACTION_ENTER = 2;
    public static final int KEY_ACTION_MOVE_LEFT = 3;
    public static final int KEY_ACTION_MOVE_RIGHT = 4;
    public static final int KEY_ACTION_MOVE_UP = 5;
    public static final int KEY_ACTION_MOVE_DOWN = 6;
    public static final int KEY_ACTION_MOVE_LINE_START = 7;
    public static final int KEY_ACTION_MOVE_LINE_END = 8;
    public static final int KEY_ACTION_MOVE_WORD_LEFT = 9;
    public static final int KEY_ACTION_MOVE_WORD_RIGHT = 10;
    public static final int KEY_ACTION_SELECT_ALL = 11;
    public static final int KEY_ACTION_COPY = 12;
    public static final int KEY_ACTION_CUT = 13;
    public static final int KEY_ACTION_PASTE = 14;
    public static final int KEY_ACTION_UNDO = 15;
    public static final int KEY_ACTION_REDO = 16;
    public static final int KEY_ACTION_BACK_PRESSED = 17;

    private ImeBridgeView mImeView;
    private InputMethodManager mImm;
    private boolean mDarkTheme = false;

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "SDL2_ttf",
            "cpp_notepad"
        };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        mImm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
        configureEdgeToEdge();
        attachImeBridgeView();
        installInsetsListener();
        applySystemBarAppearance(mDarkTheme);
    }

    private void configureEdgeToEdge() {
        Window window = getWindow();
        if (window == null) {
            return;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false);
        } else {
            View decor = window.getDecorView();
            if (decor != null) {
                int flags = View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION;
                decor.setSystemUiVisibility(flags);
            }
        }
        window.setStatusBarColor(Color.TRANSPARENT);
        window.setNavigationBarColor(Color.TRANSPARENT);
    }

    private void attachImeBridgeView() {
        if (mLayout == null || mImeView != null) {
            return;
        }
        mImeView = new ImeBridgeView(this, this);
        mImeView.setFocusable(true);
        mImeView.setFocusableInTouchMode(true);
        mImeView.setAlpha(0.0f);
        ViewGroup.LayoutParams lp = new ViewGroup.LayoutParams(1, 1);
        mLayout.addView(mImeView, lp);
    }

    private void installInsetsListener() {
        final View target = (mLayout != null) ? mLayout : getWindow().getDecorView();
        if (target == null) {
            return;
        }
        target.setOnApplyWindowInsetsListener((v, insets) -> {
            int left = 0;
            int top = 0;
            int right = 0;
            int bottom = 0;
            int imeBottom = 0;

            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                Insets bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                Insets ime = insets.getInsets(WindowInsets.Type.ime());
                left = bars.left;
                top = bars.top;
                right = bars.right;
                bottom = bars.bottom;
                imeBottom = ime.bottom;
            } else {
                left = insets.getSystemWindowInsetLeft();
                top = insets.getSystemWindowInsetTop();
                right = insets.getSystemWindowInsetRight();
                bottom = insets.getSystemWindowInsetBottom();
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
                    DisplayCutout cutout = insets.getDisplayCutout();
                    if (cutout != null) {
                        left = Math.max(left, cutout.getSafeInsetLeft());
                        top = Math.max(top, cutout.getSafeInsetTop());
                        right = Math.max(right, cutout.getSafeInsetRight());
                        bottom = Math.max(bottom, cutout.getSafeInsetBottom());
                    }
                }
                int screenH = getResources().getDisplayMetrics().heightPixels;
                if (bottom > screenH / 5) {
                    imeBottom = bottom;
                    bottom = 0;
                }
            }

            if (!mBrokenLibraries) {
                nativeSetInsets(left, top, right, bottom, imeBottom);
            }
            return insets;
        });
        target.requestApplyInsets();
    }

    private void applySystemBarAppearance(boolean darkTheme) {
        mDarkTheme = darkTheme;
        Window window = getWindow();
        if (window == null) {
            return;
        }
        View decor = window.getDecorView();
        if (decor == null) {
            return;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                int mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                        | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
                controller.setSystemBarsAppearance(darkTheme ? 0 : mask, mask);
            }
        } else {
            int flags = decor.getSystemUiVisibility();
            if (darkTheme) {
                flags &= ~View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                    flags &= ~View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                }
            } else {
                flags |= View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR;
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                    flags |= View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                }
            }
            decor.setSystemUiVisibility(flags);
        }
    }

    // --- Methods invoked via JNI from C++ PlatformBridge ---

    public float getDisplayDensity() {
        return getResources().getDisplayMetrics().density;
    }

    public void showNotepadKeyboard() {
        runOnUiThread(() -> {
            if (mImeView != null && mImm != null) {
                mImeView.requestFocus();
                mImm.showSoftInput(mImeView, InputMethodManager.SHOW_IMPLICIT);
            }
        });
    }

    public void hideNotepadKeyboard() {
        runOnUiThread(() -> {
            if (mImm != null) {
                View focus = (mImeView != null) ? mImeView : getWindow().getDecorView();
                if (focus != null) {
                    mImm.hideSoftInputFromWindow(focus.getWindowToken(), 0);
                }
            }
        });
    }

    public void setSystemBarAppearance(boolean darkTheme) {
        runOnUiThread(() -> applySystemBarAppearance(darkTheme));
    }

    public void updateImeSnapshot(String text, int selStart, int selEnd, int compStart, int compEnd) {
        NotepadInputConnection.updateSnapshot(text, selStart, selEnd, compStart, compEnd);
        runOnUiThread(() -> {
            if (mImm != null && mImeView != null && mImm.isActive(mImeView)) {
                mImm.updateSelection(mImeView, selStart, selEnd, compStart, compEnd);
            }
        });
    }

    public void sendImeKeyAction(int actionCode, boolean extendSelection) {
        if (!mBrokenLibraries) {
            nativeImeKeyAction(actionCode, extendSelection);
        }
    }

    public boolean handleImeOrHardwareKey(KeyEvent event, NotepadInputConnection ic) {
        final int keyCode = event.getKeyCode();
        final boolean ctrl = event.isCtrlPressed() || event.isMetaPressed();
        final boolean shift = event.isShiftPressed();

        if (keyCode == KeyEvent.KEYCODE_BACK) {
            sendImeKeyAction(KEY_ACTION_BACK_PRESSED, false);
            return true;
        }

        if (ctrl) {
            switch (keyCode) {
                case KeyEvent.KEYCODE_A: sendImeKeyAction(KEY_ACTION_SELECT_ALL, false); return true;
                case KeyEvent.KEYCODE_C: sendImeKeyAction(KEY_ACTION_COPY, false); return true;
                case KeyEvent.KEYCODE_X: sendImeKeyAction(KEY_ACTION_CUT, false); return true;
                case KeyEvent.KEYCODE_V: sendImeKeyAction(KEY_ACTION_PASTE, false); return true;
                case KeyEvent.KEYCODE_Z:
                    sendImeKeyAction(shift ? KEY_ACTION_REDO : KEY_ACTION_UNDO, false);
                    return true;
                case KeyEvent.KEYCODE_Y: sendImeKeyAction(KEY_ACTION_REDO, false); return true;
                case KeyEvent.KEYCODE_DPAD_LEFT: sendImeKeyAction(KEY_ACTION_MOVE_WORD_LEFT, shift); return true;
                case KeyEvent.KEYCODE_DPAD_RIGHT: sendImeKeyAction(KEY_ACTION_MOVE_WORD_RIGHT, shift); return true;
                default: break;
            }
        }

        switch (keyCode) {
            case KeyEvent.KEYCODE_DEL: sendImeKeyAction(KEY_ACTION_BACKSPACE, false); return true;
            case KeyEvent.KEYCODE_FORWARD_DEL: sendImeKeyAction(KEY_ACTION_FORWARD_DELETE, false); return true;
            case KeyEvent.KEYCODE_ENTER:
            case KeyEvent.KEYCODE_NUMPAD_ENTER:
                sendImeKeyAction(KEY_ACTION_ENTER, false);
                return true;
            case KeyEvent.KEYCODE_TAB:
                if (ic != null) {
                    ic.commitText("    ", 1);
                } else {
                    NotepadInputConnection.nativeImeCommitText("    ", 1);
                }
                return true;
            case KeyEvent.KEYCODE_DPAD_LEFT: sendImeKeyAction(KEY_ACTION_MOVE_LEFT, shift); return true;
            case KeyEvent.KEYCODE_DPAD_RIGHT: sendImeKeyAction(KEY_ACTION_MOVE_RIGHT, shift); return true;
            case KeyEvent.KEYCODE_DPAD_UP: sendImeKeyAction(KEY_ACTION_MOVE_UP, shift); return true;
            case KeyEvent.KEYCODE_DPAD_DOWN: sendImeKeyAction(KEY_ACTION_MOVE_DOWN, shift); return true;
            case KeyEvent.KEYCODE_MOVE_HOME: sendImeKeyAction(KEY_ACTION_MOVE_LINE_START, shift); return true;
            case KeyEvent.KEYCODE_MOVE_END: sendImeKeyAction(KEY_ACTION_MOVE_LINE_END, shift); return true;
            default: break;
        }

        // Handle printable hardware keyboard input cleanly without duplicating through SDLActivity
        if (!ctrl && (event.isPrintingKey() || keyCode == KeyEvent.KEYCODE_SPACE)) {
            int unicode = event.getUnicodeChar();
            if (unicode != 0) {
                String str = new String(Character.toChars(unicode));
                if (ic != null) {
                    ic.commitText(str, 1);
                } else {
                    NotepadInputConnection.nativeImeCommitText(str, 1);
                }
                return true;
            }
        }
        return false;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event.getAction() == KeyEvent.ACTION_DOWN) {
            if (event.getKeyCode() == KeyEvent.KEYCODE_VOLUME_UP ||
                    event.getKeyCode() == KeyEvent.KEYCODE_VOLUME_DOWN ||
                    event.getKeyCode() == KeyEvent.KEYCODE_VOLUME_MUTE) {
                return super.dispatchKeyEvent(event);
            }
            if (handleImeOrHardwareKey(event, null)) {
                return true;
            }
        } else if (event.getAction() == KeyEvent.ACTION_UP) {
            int kc = event.getKeyCode();
            if (kc == KeyEvent.KEYCODE_BACK || kc == KeyEvent.KEYCODE_DEL ||
                    kc == KeyEvent.KEYCODE_FORWARD_DEL || kc == KeyEvent.KEYCODE_ENTER ||
                    event.isPrintingKey() || kc == KeyEvent.KEYCODE_SPACE) {
                return true;
            }
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public void onBackPressed() {
        sendImeKeyAction(KEY_ACTION_BACK_PRESSED, false);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            applySystemBarAppearance(mDarkTheme);
        }
    }

    private static final class ImeBridgeView extends View {
        private final NotepadActivity mActivity;

        ImeBridgeView(Context context, NotepadActivity activity) {
            super(context);
            mActivity = activity;
        }

        @Override
        public boolean onCheckIsTextEditor() {
            return true;
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo outAttrs) {
            outAttrs.inputType = InputType.TYPE_CLASS_TEXT
                    | InputType.TYPE_TEXT_FLAG_MULTI_LINE
                    | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
                    | InputType.TYPE_TEXT_FLAG_AUTO_CORRECT;
            outAttrs.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI
                    | EditorInfo.IME_FLAG_NO_FULLSCREEN
                    | EditorInfo.IME_ACTION_NONE;
            return new NotepadInputConnection(this, mActivity);
        }
    }

    public static native void nativeSetInsets(int left, int top, int right, int bottom, int imeBottom);
    public static native void nativeImeKeyAction(int actionCode, boolean extendSelection);
}
