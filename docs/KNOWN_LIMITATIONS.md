# Known Limitations

1. **No physical Android device or KVM-accelerated emulator available in this build environment**
   - This project was built, unit-tested (ASan + UBSan), visually verified via host SDL2 software rendering, and cross-compiled into signed Debug and Release APKs in a headless Linux container without `/dev/kvm` or an attached Android device.
   - Live on-device verification (soft keyboard IME behavior with Gboard/Samsung Keyboard, real OpenGL ES renderer backend verification, rotation/background transitions on hardware, and real hardware frame-time/CPU/RAM measurements) **must be performed on an actual Android device** before claiming final runtime sign-off.
2. **Inline text shaping & BiDi / complex emoji limitations**
   - SDL2_ttf with HarfBuzz shapes single-line UTF-8 segments accurately, but full Unicode Bidirectional (RTL/Arabic/Hebrew) visual cursor reordering and color-emoji fallback fonts are not bundled (only Inter 4.1 is bundled to keep APK size lean).
3. **Word-wrapping measurement cost on very large single documents**
   - `TextEditor::rebuildLayout()` re-wraps paragraphs when `Document::version()`, viewport width, or font size changes. For typical notes (hundreds to a few thousand lines) this is fast; for multi-megabyte single-line files, incremental paragraph-level relayout and a piece-table/rope buffer would be the next optimization step.
4. **Selection handle UX**
   - Touch teardrop selection handles support resizing existing selections, and double-/triple-tap select word/line. Adding a press-and-hold magnifier loupe and drag-from-long-press gesture would further match stock Android polish.
5. **Release signing key**
   - `android/evaluation.jks` is a self-signed engineering evaluation keystore so `app-release.apk` can be installed directly via `adb install`. Replace it with your private production keystore via environment variables (`KEYSTORE_PATH`, `KEYSTORE_PASSWORD`, `KEY_ALIAS`, `KEY_PASSWORD`) before publishing.
6. **Hardware keyboard dead keys / AltGr**
   - `NotepadActivity.handleImeOrHardwareKey` uses `event.getUnicodeChar()` for printable hardware keys. Dead-key diacritic composition on physical keyboards is not yet tracked.
