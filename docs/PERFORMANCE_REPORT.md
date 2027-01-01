# Graphics Performance Report — C++ Notepad

> **Honesty Statement**: Physical Android hardware measurements have **NOT** yet been executed because this build environment has no attached Android device and no `/dev/kvm` hardware virtualization. Below are the **actual measured numbers from the host SDL2 software preview build** followed by the exact **instrumentation & benchmark protocol** to collect verified Android device metrics using the built-in Performance HUD and `adb`.

## 1. Built-In Profiling Instrumentation

The C++ application includes a zero-allocation rolling profiler (`PerformanceMetrics`):
- **Startup time** (`startupMs`): measured from entry of `Application::init()` until first layout and IME snapshot push. Logged to logcat (`Application: Startup completed in ... ms`).
- **Frame time** (`avgFrameMs`, `maxFrameMs` over a 60-frame fixed ring buffer).
- **Input-to-render latency** (`lastInputLatencyMs`): delta from input event receipt (`SDL_KEYDOWN`/pointer/IME enqueue) to end of `SDL_RenderPresent`.
- **Verified renderer backend**: actual `SDL_RendererInfo::name`, `SDL_RENDERER_ACCELERATED`, and `SDL_RENDERER_PRESENTVSYNC` flags (never assumed).
- **Resident memory (RSS)**: sampled once per second from `/proc/self/statm`.
- **Draw call count** and **LRU text texture cache hit/miss ratio**.

Toggle live in-app via **More options (⋮) → Performance HUD**.

## 2. Host Software Preview Baseline (Non-Device Reference)

| Metric | Host Value (`render_preview`, x86_64 Linux) |
| --- | --- |
| Renderer backend | `SDL_SW_Preview (SW)` (CPU software surface, **not** GPU) |
| Output resolution | `1080 × 2340` @ `2.75x` density |
| Draw calls (main editor frame) | `34` |
| Resident memory (RSS) | `~18.9 – 20.1 MB` (includes software framebuffer surface + Inter fonts + FreeType/HarfBuzz) |
| Steady-state heap allocations in `Renderer` | `0` (reusable `vertices_` and `indices_` buffers) |

*(Note: Frame times shown in `02_dark_editor_hud.png` are synthetic preview samples seeded in `tools/render_preview.cpp` purely to illustrate the HUD layout; real hardware measurements must be captured on device.)*

## 3. Target Device Measurement Protocol

Run the following on your target Android smartphone (especially low-end/mid-range hardware):

```bash
# Install release APK (optimized -O2 native build)
adb install -r app/build/outputs/apk/release/app-release.apk

# Measure cold start & verify actual SDL renderer backend
adb shell am force-stop com.isha.cppnotepad
adb logcat -c
adb shell am start -W -n com.isha.cppnotepad/.NotepadActivity
adb logcat -d -s Renderer TextRenderer Application

# Measure RSS memory consumption after opening & editing notes
adb shell dumpsys meminfo com.isha.cppnotepad

# Measure idle CPU usage (leave app open with blinking cursor for 30s)
adb shell top -b -n 3 -d 5 -p $(adb shell pidof com.isha.cppnotepad)

# Measure active frame pacing during scrolling / typing
adb shell dumpsys gfxinfo com.isha.cppnotepad reset
# ... scroll and type for 30 seconds ...
adb shell dumpsys gfxinfo com.isha.cppnotepad
```

### Device Results Table (Fill After On-Device Run)

| Metric | Target | Measured on Device |
| --- | --- | --- |
| Device model / Android version / SoC | — | *Pending* |
| SDL renderer backend (`Renderer` log) | `opengles2` (GPU+VSync) | *Pending* |
| Cold startup (`am start -W` TotalTime) | < 400 ms | *Pending* |
| Average frame time (active scroll/typing) | ≤ 16.6 ms (60 FPS) | *Pending* |
| P99 / max frame-time spike | < 24 ms | *Pending* |
| Idle CPU usage (blinking caret only) | < 2% | *Pending* |
| Total PSS / RSS memory | < 60 MB | *Pending* |
| Input-to-render latency (Performance HUD) | < 25 ms | *Pending* |
