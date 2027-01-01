# Test Report — C++ Notepad (`com.isha.cppnotepad`)

> **Environment notice**: Executed in a headless Linux x86_64 container (Ubuntu 24.04, GCC 13.3.0, OpenJDK 21, Android SDK 35, NDK 27.3.13750724). No physical Android device or `/dev/kvm`-accelerated emulator is attached in this environment, so runtime Android device/IME tests are explicitly listed as **NOT EXECUTED — Pending physical device**.

## 1. Host Unit Tests (ASan + UBSan)

Command:
```bash
cmake -S . -B build-tests -G Ninja -DENABLE_SANITIZERS=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure --verbose
```

Compiler flags: `-std=c++17 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -g`

| Test Suite | Test Case | Status |
| --- | --- | --- |
| `Utf8` | `Utf8CodepointAndWordCounts` (ASCII, Latin accented, Devanagari, Greek, 4-byte emoji) | PASS |
| `Utf8` | `Utf8ToUtf16SurrogateMapping` (exact bidirectional offsets + mid-surrogate snapping) | PASS |
| `Utf8` | `Utf8BoundarySnappingAndLineEndings` (CRLF/CR → LF, comma formatting) | PASS |
| `Utf8` | `Utf8WordBoundaries` (word start/end/prev navigation) | PASS |
| `Document` | `DocumentBasicEditingAndStats` (line index, char/word counts, title/preview) | PASS |
| `Document` | `DocumentSelectionReplaceDelete` (range replace, select all, delete selection) | PASS |
| `Document` | `DocumentUndoRedoAndCursorRestore` (undo/redo stack, redo invalidation) | PASS |
| `Document` | `DocumentImeComposingAndCommit` (composing range update, Unicode commit, single undo) | PASS |
| `Document` | `DocumentImeDeleteSurroundingUtf16` (surrogate-pair UTF-16 deletion) | PASS |
| `Document` | `DocumentUnicodeBackspaceSafety` (multi-byte codepoint deletion without splitting UTF-8) | PASS |
| `FileStorage` | `FileStorageAtomicRoundTripAndPathSafety` (atomic temp+fsync+rename, traversal rejection) | PASS |
| `FileStorage` | `FileStorageJsonEscapeRoundTrip` (quotes, tabs, newlines, backslashes, emoji) | PASS |
| `NoteManager` | `NoteManagerCrudAndRestartRecovery` (multi-note save, unsaved draft, theme/state recovery, delete fallback) | PASS |

**Result**: **13/13 passed**, 0 assertion failures, 0 compiler warnings, 0 ASan/UBSan findings (`0.09s` total).

> **Bug caught & fixed by tests**: `NoteManager::loadIndex()` and `NoteManager::loadState()` initially failed to call `skipWhitespace()` after `consumeChar(data, pos, ':')` before `FileStorage::jsonUnescape()`. Fixed and re-verified cleanly.

## 2. Host Visual Rendering Verification

Rendered 6 full-resolution (1080×2340 @ 2.75x density) screens directly through the C++17 `Renderer`, `TextRenderer` (SDL2_ttf + FreeType + HarfBuzz + Inter 4.1), `IconRenderer` (SDF vector icons), `TextEditor`, `UIManager`, and `ThemeManager`:

- `01_light_editor.png` — Light theme palette (`#F5F6F8`, `#FFFFFF`, `#202124`, `#315EFB`), toolbar buttons, badge, caret, status bar.
- `02_dark_editor_hud.png` — Dark theme palette (`#111318`, `#191C23`, `#F1F3F5`, `#8AA4FF`), multi-paragraph wrapping, Performance HUD positioned at bottom-right.
- `03_light_selection.png` — Multi-line selection highlight, teardrop handles, floating `Cut | Copy | Paste | All` toolbar.
- `04_light_more_menu.png` — Floating dropdown menu card with shadow, dividers, disabled states, theme toggle, diagnostics, delete option.
- `05_dark_notes_sheet.png` — Saved notes sheet showing 3 notes, active highlight bar, previews, per-note delete icons, `+ New` button.
- `06_light_delete_dialog.png` — Delete confirmation modal with 2-line wrapped copy and `Cancel`/`Delete` buttons.

> **Visual polish fixes caught & applied**: Fixed multi-note seeding in preview tool, added 2-line word wrapping for the delete confirmation message, and moved the Performance HUD to the bottom-right corner so top writing lines stay unobstructed.

## 3. On-Device Android Acceptance Checklist

| Check | Status |
| --- | --- |
| Application installs & launches on Android | NOT EXECUTED (no device/KVM in container) |
| Verified GPU-accelerated `SDL_Renderer` backend (`opengles2`) | NOT EXECUTED (check `adb logcat -s Renderer` or Performance HUD on device) |
| Soft keyboard opens, avoids covering active text area | NOT EXECUTED |
| IME composing text, autocorrect, cursor movement, Unicode | NOT EXECUTED |
| Copy / Cut / Paste with Android system clipboard | NOT EXECUTED |
| Notes persist across app kill & restart | Verified in host unit tests; NOT EXECUTED on device |
| Dark/Light theme + system bar icon brightness | Verified in host preview; NOT EXECUTED on device |
| Screen rotation preserves content & caret | NOT EXECUTED |
| Background/foreground & low-memory transitions | NOT EXECUTED |
| Memory leak check over extended session | Host ASan clean; NOT EXECUTED on device (`dumpsys meminfo`) |
