# Dependencies and Licenses

All third-party dependencies are strictly minimal and chosen for direct C++17 rendering, text shaping, and Android packaging.

| Dependency | Version | Purpose | License |
| --- | --- | --- | --- |
| **SDL2** | 2.32.10 | Windowing, events, `SDL_Renderer`, clipboard, Android bridge (`SDLActivity`) | zlib License |
| **SDL2_ttf** | 2.24.0 | TrueType font rendering via `SDL_Surface` / `SDL_Texture` | zlib License |
| **FreeType** (vendored in SDL2_ttf) | Bundled | Glyph rasterization and hinting | FreeType License (FTL) / GPLv2 dual (FTL chosen) |
| **HarfBuzz** (vendored in SDL2_ttf) | Bundled | Unicode complex script shaping and kerning | Old MIT License |
| **Inter** (`Regular`, `Medium`, `SemiBold`) | 4.1 | Clean UI & body sans-serif font family (`assets/fonts/`) | SIL Open Font License 1.1 (`INTER_OFL_LICENSE.txt`) |
| **Android NDK** | 27.3.13750724 (r27d LTS) | Cross-compilation toolchain (`arm64-v8a`, `armeabi-v7a`, `x86_64`) | Apache 2.0 / NCSA (LLVM) |
| **Android SDK / AGP** | compileSdk 35, targetSdk 35, minSdk 24, AGP 8.6.1 | APK packaging, signing, and platform APIs | Apache 2.0 |

## Intentionally Omitted Dependencies

- **No AndroidX / Material Components / AppCompat / Compose / Kotlin stdlib** — zero conventional Android UI frameworks.
- **No SDL_image** — all toolbar, menu, and dialog icons are procedurally rasterized in C++ via signed-distance-field (`IconRenderer`).
- **No third-party JSON library** — a compact, strict JSON escaper/parser handles `index.json` and `state.json`.
- **No third-party test framework** — `tests/test_framework.hpp` is a clean dependency-free C++17 harness compiled with ASan & UBSan.
