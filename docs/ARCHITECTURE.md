# Architecture — C++ Notepad

C++ Notepad (`com.isha.cppnotepad`) is an Android productivity application whose **entire UI, rendering pipeline, text layout engine, input handling, document model, undo/redo history, and persistence layer** are implemented in **C++17**. Java is strictly limited to the minimal `SDLActivity` host lifecycle, `WindowInsets` reporting, system bar icon tinting, and a non-visual `BaseInputConnection` bridge for Android soft keyboard IME semantics.

## Module Breakdown

```
app/src/main/cpp/
├── include/ & src/core/
│   ├── Application.*         # Main loop, SDL lifecycle, event dispatch, demand-driven sleep
│   ├── ThemeManager.*        # Exact Light & Dark palette tokens + semantic derived colors
│   ├── PerformanceMetrics.*  # Zero-alloc 60-frame ring buffer, input latency, /proc/self/statm RSS
│   └── Logger.*              # Cross-platform Android logcat / stderr logger
├── include/ & src/graphics/
│   ├── Renderer.*            # RAII SDL_Renderer wrapper + reusable SDL_Vertex geometry buffers
│   ├── IconRenderer.*        # Procedural SDF anti-aliased 24x24 vector icons cached as textures
│   └── TextRenderer.*        # SDL_ttf (FreeType + HarfBuzz) font pool + bounded LRU texture cache
├── include/ & src/editor/
│   ├── Utf8.*                # UTF-8 codec, UTF-16 surrogate offset mapping, word boundaries
│   ├── UndoStack.*           # Bounded (256-entry) command history with 600ms typing coalescing
│   ├── Document.*            # Text buffer, line index, selection, composing range, stats
│   └── TextEditor.*          # Word-wrapped visual layout, caret, selection handles, inertia scroll
├── include/ & src/storage/
│   ├── FileStorage.*         # Atomic POSIX writes (tmp + fsync + rename), path guard, JSON codec
│   └── NoteManager.*         # Multi-note index, CRUD, theme & crash-safe draft recovery
├── include/ & src/ui/
│   ├── Button.*              # Touch-friendly (48dp+) ghost/menu/filled/tonal button component
│   └── UIManager.*           # Toolbars, floating selection bar, dropdown menu, notes sheet, dialogs
└── include/ & src/platform/
    ├── InputManager.*        # Unified touch/mouse pointer translation, multi-tap, fling velocity
    └── PlatformBridge.*      # Thread-safe JNI queue + UTF-16 shadow snapshot for Android IME
```

## Android Integration Strategy

SDL2's default `SDLInputConnection` converts `setComposingText()` into simulated backspaces and `nativeCommitText()`, which breaks IME composing underlines, autocorrect, swipe typing, cursor repositioning, and selection editing. It also lacks `WindowInsets` (`systemBars | displayCutout | ime`).

To solve this cleanly without replacing the C++ UI with Android Views:

1. `NotepadActivity` extends `org.libsdl.app.SDLActivity` and attaches a **1×1 transparent, non-visual `ImeBridgeView`** returning `NotepadInputConnection`.
2. `NotepadInputConnection` handles `commitText`, `setComposingText`, `setComposingRegion`, `finishComposingText`, `deleteSurroundingText`, `deleteSurroundingTextInCodePoints`, `setSelection`, `getTextBeforeCursor`, `getTextAfterCursor`, `getSelectedText`, `getExtractedText`, `performEditorAction`, and `performContextMenuAction`.
3. A **mutex-protected UTF-16 shadow snapshot** is pushed from C++ whenever `Document::version()` changes so synchronous IME queries on the UI thread never deadlock against the SDL thread.
4. Incoming IME commands are converted using exact UTF-16 ↔ UTF-8 surrogate math (avoiding Android Modified UTF-8 bugs on supplementary-plane characters), queued behind a mutex, and wake `SDL_WaitEventTimeout` via a registered `SDL_USEREVENT`.
5. `WindowInsets` listeners report `(left, top, right, bottom, imeBottom)` in exact pixels (API 30+ `WindowInsets.Type.systemBars() | displayCutout() | ime()`, with API 24–29 fallback).

## Demand-Driven Rendering & Resource Lifecycle

- **Idle battery efficiency**: `SDL_WaitEventTimeout` blocks until an event, cursor blink toggle (530 ms), toast expiry, or active animation frame arrives. While unfocused or backgrounded, rendering stops completely.
- **Zero steady-state heap allocations**: `Renderer` reuses pre-reserved `vertices_` and `indices_` vectors across frames; `PerformanceMetrics` uses a fixed `std::array<double, 60>`.
- **Texture caching**: `TextRenderer` keeps up to 192 rendered UTF-8 line textures in an LRU cache; `IconRenderer` rasterizes SDF vector icons once per `(IconId, sizePx)` and tints them via `SDL_SetTextureColorMod`.
- **Android lifecycle handling**:
  - `SDL_APP_WILLENTERBACKGROUND` / `SDL_APP_TERMINATING`: atomically persists session state and any unsaved draft.
  - `SDL_APP_LOWMEMORY`: trims the LRU text cache down to 32 entries.
  - `SDL_RENDER_TARGETS_RESET` / `SDL_RENDER_DEVICE_RESET`: invalidates all GPU textures so they rebuild cleanly on the next frame.
  - `SDL_WINDOWEVENT_SIZE_CHANGED` / `RESIZED`: refreshes density/layout and preserves caret visibility.
- **Renderer verification**: `Renderer::init()` requests `SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC`, gracefully falls back to non-VSync accelerated or software rendering if unavailable, and logs/displays the actual `SDL_RendererInfo::name` and flags in the Performance HUD.

## Persistence Layout (App-Private Storage)

```
<Context.getFilesDir()>/
├── state.json                 # Last active note ID, theme mode, caret byte, scrollY, draft flag
└── notes/
    ├── index.json             # Sorted metadata list (id, title, preview, updatedAtMs, counts)
    ├── active_draft.txt       # Present only when active buffer has unsaved edits
    └── note_<timestamp>.txt   # Individual UTF-8 note content files
```

All writes go through `writeAtomic()` (`<path>.tmp` → `write` loop → `fsync` → `close` → `rename`).
