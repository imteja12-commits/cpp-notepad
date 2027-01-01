#include "platform/PlatformBridge.hpp"

#include "core/Logger.hpp"
#include "core/PerformanceMetrics.hpp"

#include <SDL.h>
#include <mutex>

#if defined(__ANDROID__)
#include <jni.h>
#endif

namespace notepad {

namespace {
struct BridgeState {
    std::mutex mutex;
    std::vector<ImeCommand> queue;
    Insets insets{};
    uint32_t wakeEventType{0};
};

BridgeState& state() {
    static BridgeState s;
    return s;
}

#if defined(__ANDROID__)
jobject getActivityObject(JNIEnv* env) {
    if (!env) {
        return nullptr;
    }
    return static_cast<jobject>(SDL_AndroidGetActivity());
}

void callVoidMethod(const char* name) {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = getActivityObject(env);
    if (!env || !activity) return;
    jclass cls = env->GetObjectClass(activity);
    if (cls) {
        jmethodID mid = env->GetMethodID(cls, name, "()V");
        if (mid) {
            env->CallVoidMethod(activity, mid);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(activity);
}

std::string jstringToUtf8(JNIEnv* env, jstring jstr) {
    if (!env || !jstr) {
        return {};
    }
    // Convert via UTF-16 -> UTF-8 to avoid Android Modified UTF-8 issues for 4-byte emoji/supplementary planes!
    const jsize len = env->GetStringLength(jstr);
    if (len <= 0) {
        return {};
    }
    const jchar* chars = env->GetStringChars(jstr, nullptr);
    if (!chars) {
        return {};
    }
    std::string out;
    out.reserve(static_cast<size_t>(len) * 2);
    for (jsize i = 0; i < len; ++i) {
        uint32_t cp = chars[i];
        if (cp >= 0xD800u && cp <= 0xDBFFu && (i + 1) < len) {
            const uint32_t low = chars[i + 1];
            if (low >= 0xDC00u && low <= 0xDFFFu) {
                cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                ++i;
            }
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
    env->ReleaseStringChars(jstr, chars);
    return out;
}

jstring utf8ToJString(JNIEnv* env, const std::string& utf8) {
    std::vector<jchar> utf16;
    utf16.reserve(utf8.size());
    size_t i = 0;
    while (i < utf8.size()) {
        uint32_t cp = 0xFFFDu;
        const uint8_t b0 = static_cast<uint8_t>(utf8[i]);
        if (b0 < 0x80u) {
            cp = b0;
            ++i;
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < utf8.size()) {
            cp = ((b0 & 0x1Fu) << 6) | (static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu);
            i += 2;
        } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < utf8.size()) {
            cp = ((b0 & 0x0Fu) << 12) |
                 ((static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu) << 6) |
                 (static_cast<uint8_t>(utf8[i + 2]) & 0x3Fu);
            i += 3;
        } else if ((b0 & 0xF8u) == 0xF0u && i + 3 < utf8.size()) {
            cp = ((b0 & 0x07u) << 18) |
                 ((static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu) << 12) |
                 ((static_cast<uint8_t>(utf8[i + 2]) & 0x3Fu) << 6) |
                 (static_cast<uint8_t>(utf8[i + 3]) & 0x3Fu);
            i += 4;
        } else {
            ++i;
        }

        if (cp >= 0x10000u) {
            cp -= 0x10000u;
            utf16.push_back(static_cast<jchar>(0xD800u | (cp >> 10)));
            utf16.push_back(static_cast<jchar>(0xDC00u | (cp & 0x3FFu)));
        } else {
            utf16.push_back(static_cast<jchar>(cp));
        }
    }
    return env->NewString(utf16.data(), static_cast<jsize>(utf16.size()));
}
#endif
} // namespace

PlatformBridge& PlatformBridge::instance() noexcept {
    static PlatformBridge bridge;
    return bridge;
}

void PlatformBridge::setWakeEventType(uint32_t eventType) noexcept {
    std::lock_guard<std::mutex> lock(state().mutex);
    state().wakeEventType = eventType;
}

void PlatformBridge::notifyWakeEvent() const noexcept {
    uint32_t evtType = 0;
    {
        std::lock_guard<std::mutex> lock(state().mutex);
        evtType = state().wakeEventType;
    }
    if (evtType != 0) {
        SDL_Event ev{};
        ev.type = evtType;
        SDL_PushEvent(&ev);
    }
}

void PlatformBridge::enqueueCommand(ImeCommand cmd) {
    if (cmd.timestampUs == 0) {
        cmd.timestampUs = PerformanceMetrics::nowUs();
    }
    {
        std::lock_guard<std::mutex> lock(state().mutex);
        state().queue.push_back(std::move(cmd));
    }
    notifyWakeEvent();
}

std::vector<ImeCommand> PlatformBridge::drainCommands() {
    std::vector<ImeCommand> out;
    {
        std::lock_guard<std::mutex> lock(state().mutex);
        out.swap(state().queue);
    }
    return out;
}

void PlatformBridge::setInitialInsets(const Insets& insets) noexcept {
    std::lock_guard<std::mutex> lock(state().mutex);
    state().insets = insets;
}

Insets PlatformBridge::latestInsets() const noexcept {
    std::lock_guard<std::mutex> lock(state().mutex);
    return state().insets;
}

void PlatformBridge::updateInsetsFromPlatform(const Insets& insets) {
    {
        std::lock_guard<std::mutex> lock(state().mutex);
        state().insets = insets;
    }
    ImeCommand cmd;
    cmd.type = ImeCommandType::UpdateInsets;
    cmd.insets = insets;
    enqueueCommand(std::move(cmd));
}

std::string PlatformBridge::getStorageDir() const {
#if defined(__ANDROID__)
    const char* path = SDL_AndroidGetInternalStoragePath();
    if (path && path[0] != '\0') {
        return std::string(path);
    }
#endif
    char* pref = SDL_GetPrefPath("com.isha", "cppnotepad");
    if (pref) {
        std::string res(pref);
        SDL_free(pref);
        return res;
    }
    return ".";
}

float PlatformBridge::getDisplayDensity() const noexcept {
#if defined(__ANDROID__)
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = getActivityObject(env);
    if (env && activity) {
        jclass cls = env->GetObjectClass(activity);
        float density = 1.0f;
        if (cls) {
            jmethodID mid = env->GetMethodID(cls, "getDisplayDensity", "()F");
            if (mid) {
                density = env->CallFloatMethod(activity, mid);
            }
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                density = 1.0f;
            }
            env->DeleteLocalRef(cls);
        }
        env->DeleteLocalRef(activity);
        if (density >= 0.5f && density <= 6.0f) {
            return density;
        }
    }
#endif
    return 1.0f;
}

bool PlatformBridge::hasClipboardText() const {
    return SDL_HasClipboardText() == SDL_TRUE;
}

std::string PlatformBridge::getClipboardText() const {
    char* txt = SDL_GetClipboardText();
    if (!txt) {
        return {};
    }
    std::string out(txt);
    SDL_free(txt);
    return out;
}

bool PlatformBridge::setClipboardText(const std::string& text) const {
    return SDL_SetClipboardText(text.c_str()) == 0;
}

void PlatformBridge::showSoftKeyboard() const {
#if defined(__ANDROID__)
    callVoidMethod("showNotepadKeyboard");
#else
    SDL_StartTextInput();
#endif
}

void PlatformBridge::hideSoftKeyboard() const {
#if defined(__ANDROID__)
    callVoidMethod("hideNotepadKeyboard");
#else
    SDL_StopTextInput();
#endif
}

void PlatformBridge::setSystemBarAppearance(bool darkTheme) const {
#if defined(__ANDROID__)
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = getActivityObject(env);
    if (!env || !activity) return;
    jclass cls = env->GetObjectClass(activity);
    if (cls) {
        jmethodID mid = env->GetMethodID(cls, "setSystemBarAppearance", "(Z)V");
        if (mid) {
            env->CallVoidMethod(activity, mid, static_cast<jboolean>(darkTheme ? JNI_TRUE : JNI_FALSE));
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(activity);
#else
    (void)darkTheme;
#endif
}

void PlatformBridge::pushImeSnapshot(const std::string& utf8Text,
                                     int selStartUtf16, int selEndUtf16,
                                     int compStartUtf16, int compEndUtf16) const {
#if defined(__ANDROID__)
    JNIEnv* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    jobject activity = getActivityObject(env);
    if (!env || !activity) return;
    jclass cls = env->GetObjectClass(activity);
    if (cls) {
        jmethodID mid = env->GetMethodID(cls, "updateImeSnapshot", "(Ljava/lang/String;IIII)V");
        if (mid) {
            jstring jtext = utf8ToJString(env, utf8Text);
            if (jtext) {
                env->CallVoidMethod(activity, mid, jtext,
                                    static_cast<jint>(selStartUtf16),
                                    static_cast<jint>(selEndUtf16),
                                    static_cast<jint>(compStartUtf16),
                                    static_cast<jint>(compEndUtf16));
                env->DeleteLocalRef(jtext);
            }
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        env->DeleteLocalRef(cls);
    }
    env->DeleteLocalRef(activity);
#else
    (void)utf8Text;
    (void)selStartUtf16;
    (void)selEndUtf16;
    (void)compStartUtf16;
    (void)compEndUtf16;
#endif
}

} // namespace notepad

#if defined(__ANDROID__)
extern "C" {

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadActivity_nativeSetInsets(
    JNIEnv*, jclass, jint left, jint top, jint right, jint bottom, jint imeBottom) {
    notepad::Insets in;
    in.left = static_cast<float>(left);
    in.top = static_cast<float>(top);
    in.right = static_cast<float>(right);
    in.bottom = static_cast<float>(bottom);
    in.imeBottom = static_cast<float>(imeBottom);
    notepad::PlatformBridge::instance().updateInsetsFromPlatform(in);
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeCommitText(
    JNIEnv* env, jclass, jstring text, jint newCursorPosition) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::CommitText;
    cmd.text = notepad::jstringToUtf8(env, text);
    cmd.arg1 = static_cast<int>(newCursorPosition);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeSetComposingText(
    JNIEnv* env, jclass, jstring text, jint newCursorPosition) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::SetComposingText;
    cmd.text = notepad::jstringToUtf8(env, text);
    cmd.arg1 = static_cast<int>(newCursorPosition);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeFinishComposingText(
    JNIEnv*, jclass) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::FinishComposingText;
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeDeleteSurroundingText(
    JNIEnv*, jclass, jint beforeLength, jint afterLength) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::DeleteSurroundingUtf16;
    cmd.arg1 = static_cast<int>(beforeLength);
    cmd.arg2 = static_cast<int>(afterLength);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeDeleteSurroundingCodePoints(
    JNIEnv*, jclass, jint beforeLength, jint afterLength) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::DeleteSurroundingCodepoints;
    cmd.arg1 = static_cast<int>(beforeLength);
    cmd.arg2 = static_cast<int>(afterLength);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadInputConnection_nativeImeSetSelection(
    JNIEnv*, jclass, jint start, jint end) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::SetSelectionUtf16;
    cmd.arg1 = static_cast<int>(start);
    cmd.arg2 = static_cast<int>(end);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

JNIEXPORT void JNICALL
Java_com_isha_cppnotepad_NotepadActivity_nativeImeKeyAction(
    JNIEnv*, jclass, jint actionCode, jboolean extendSelection) {
    notepad::ImeCommand cmd;
    cmd.type = notepad::ImeCommandType::KeyAction;
    cmd.keyAction = static_cast<notepad::ImeKeyAction>(actionCode);
    cmd.flag = (extendSelection == JNI_TRUE);
    notepad::PlatformBridge::instance().enqueueCommand(std::move(cmd));
}

} // extern "C"
#endif
