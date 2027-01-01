# C++ Notepad (`com.isha.cppnotepad`)

A minimal, polished Android Notepad application built primarily in **C++17** using **Android NDK**, **SDL2**, **SDL_Renderer**, **SDL_ttf (FreeType + HarfBuzz)**, and **CMake** — with zero conventional Android UI frameworks (no Kotlin, no Java UI widgets, no AndroidX, no Compose).

Every visual element — toolbar, writing canvas, word-wrapped text, cursor, selection highlights and handles, composing underline, bottom status bar, floating selection bar, dropdown menu, saved-notes sheet, confirmation dialogs, SDF vector icons, toast notifications, and performance HUD — is rendered directly by the C++17 graphics pipeline.

## Project Structure

```
cpp-notepad/
├── CMakeLists.txt                       # Host unit tests (ASan/UBSan) + optional preview renderer
├── build.gradle / settings.gradle       # Android Studio / Gradle project (AGP 8.6.1)
├── app/
│   ├── build.gradle                     # com.isha.cppnotepad, minSdk 24, targetSdk 35, NDK 27.3
│   └── src/main/
│       ├── AndroidManifest.xml
│       ├── assets/fonts/                # Inter 4.1 (Regular, Medium, SemiBold) + OFL license
│       ├── java/
│       │   ├── org/libsdl/app/          # SDL2 2.32.10 Android bridge
│       │   └── com/isha/cppnotepad/     # Thin NotepadActivity + NotepadInputConnection IME bridge
│       ├── res/                         # Adaptive launcher icons, strings, edge-to-edge theme
│       └── cpp/
│           ├── CMakeLists.txt           # Android NDK build (SDL2 + SDL2_ttf + HarfBuzz + cpp_notepad)
│           ├── include/                 # core, graphics, editor, storage, ui, platform headers
│           └── src/                     # C++17 implementation
├── tests/                               # Dependency-free C++17 unit tests
├── tools/render_preview.cpp             # Host SDL2 software UI screenshot renderer
├── third_party/                         # Vendored SDL2-2.32.10 and SDL2_ttf-2.24.0
├── docs/                                # Architecture, licenses, test & perf reports, limitations
└── android/evaluation.jks               # Self-signed evaluation release keystore
```

## Features

- **Full C++17 UI & Rendering Pipeline**: Demand-driven `SDL_WaitEventTimeout` loop, `SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC` with verified backend logging, LRU text texture cache, SDF anti-aliased vector icons (no emojis), pre-allocated `SDL_Vertex` geometry buffers.
- **Sophisticated Neutral Design**: Exact Light (`#F5F6F8` / `#FFFFFF` / `#202124` / `#315EFB`) and Dark (`#111318` / `#191C23` / `#F1F3F5` / `#8AA4FF`) palettes, 8dp spacing grid, 48dp minimum touch targets, edge-to-edge system bar & display cutout insets.
- **Note Editing**: Multiline word-wrapped editing, Unicode/UTF-8 safety, blinking caret, double-tap word / triple-tap line selection, teardrop selection handles, floating selection toolbar (`Cut`, `Copy`, `Paste`, `All`), bounded undo/redo with typing coalescing, inertial fling scrolling, hardware keyboard shortcuts (`Ctrl+A/C/X/V/Z/Y/S/N`, `Shift+Arrows`, `Home`/`End`).
- **Android IME Bridge**: Non-visual `ImeBridgeView` + `NotepadInputConnection` supporting `commitText`, `setComposingText`, `finishComposingText`, `deleteSurroundingText`, `deleteSurroundingTextInCodePoints`, `setSelection`, and a mutex-protected UTF-16 shadow snapshot synced from C++.
- **Note Management & Persistence**: Create, save, open, switch, and delete multiple notes (with confirmation dialog), unsaved changes prompt (`Cancel`/`Discard`/`Save`), atomic POSIX writes (`tmp` + `fsync` + `rename`), crash-safe draft restoration across app restarts.
- **Performance HUD**: Toggleable via **More options → Performance HUD** to inspect verified SDL renderer backend, accelerated/VSync status, average/max frame time, input-to-render latency, RSS memory, draw calls, and text texture cache hit rate.

## UI Previews

Rendered directly from the C++17 `SDL_Renderer` + `SDL_ttf` pipeline (`tools/render_preview.cpp`, `1080×2340` @ `2.75×`):

| Light Editor | Dark Editor + HUD | Selection & Bar |
| :---: | :---: | :---: |
| ![Light Editor](preview_out/01_light_editor.png) | ![Dark Editor HUD](preview_out/02_dark_editor_hud.png) | ![Selection](preview_out/03_light_selection.png) |

| More Menu | Saved Notes (Dark) | Delete Dialog |
| :---: | :---: | :---: |
| ![More Menu](preview_out/04_light_more_menu.png) | ![Notes Sheet](preview_out/05_dark_notes_sheet.png) | ![Delete Dialog](preview_out/06_light_delete_dialog.png) |

*(Frame times shown in the HUD preview image are synthetic placeholders; see [Graphics Performance Report](docs/PERFORMANCE_REPORT.md) for device profiling instructions.)*

## Build Instructions

### Prerequisites

- Android Studio (Koala / Ladybug or newer) **or** command-line toolchain:
  - JDK 17 or 21
  - Android SDK (`platforms;android-35`, `build-tools;35.0.0`)
  - Android NDK `27.3.13750724`
  - CMake `3.22.1`
  - Ninja (optional, recommended for host tests)

### 0. Fetch Vendored SDL2 & SDL2_ttf Sources

```bash
./scripts/fetch_third_party.sh
```

### 1. Run Host Unit Tests (with ASan & UBSan)

```bash
cmake -S . -B build-tests -G Ninja -DENABLE_SANITIZERS=ON
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure --verbose
```

### 2. Build Debug & Release APKs

```bash
./gradlew assembleDebug assembleRelease
```

Output APKs:
- Debug: `app/build/outputs/apk/debug/app-debug.apk`
- Release: `app/build/outputs/apk/release/app-release.apk`

For production signing, provide your own keystore via environment variables:

```bash
export KEYSTORE_PATH=/path/to/release.jks
export KEYSTORE_PASSWORD=...
export KEY_ALIAS=...
export KEY_PASSWORD=...
./gradlew assembleRelease
```

### 3. Install on an Android Device

```bash
adb install -r app/build/outputs/apk/debug/app-debug.apk
# or release:
adb install -r app/build/outputs/apk/release/app-release.apk

# Launch
adb shell am start -n com.isha.cppnotepad/.NotepadActivity

# View native logs (renderer backend, startup time, lifecycle)
adb logcat -s Renderer TextRenderer Application Main
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Dependencies and Licenses](docs/DEPENDENCIES_AND_LICENSES.md)
- [Test Report](docs/TEST_REPORT.md)
- [Graphics Performance Report](docs/PERFORMANCE_REPORT.md)
- [Known Limitations](docs/KNOWN_LIMITATIONS.md)
