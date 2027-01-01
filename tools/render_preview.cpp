#include "core/PerformanceMetrics.hpp"
#include "core/ThemeManager.hpp"
#include "core/Types.hpp"
#include "editor/Document.hpp"
#include "editor/TextEditor.hpp"
#include "graphics/IconRenderer.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/TextRenderer.hpp"
#include "storage/FileStorage.hpp"
#include "storage/NoteManager.hpp"
#include "ui/UIManager.hpp"

#include <SDL.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

using namespace notepad;

namespace {

void saveBmp(SDL_Surface* surface, const std::string& path) {
    if (SDL_SaveBMP(surface, path.c_str()) != 0) {
        std::fprintf(stderr, "Failed to save %s: %s\n", path.c_str(), SDL_GetError());
    } else {
        std::printf("Saved %s\n", path.c_str());
    }
}

void renderScene(const std::string& outPath, int w, int h, float density,
                 ThemeMode mode, OverlayMode overlay, bool withSelection,
                 bool withDiagnostics, bool withIme, const std::string& fontDir,
                 NoteManager& notes, Document& doc) {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) {
        std::fprintf(stderr, "Surface alloc failed\n");
        return;
    }

    Renderer renderer;
    if (!renderer.initSoftware(surf)) {
        SDL_FreeSurface(surf);
        return;
    }

    TextRenderer text;
    if (!text.init(fontDir)) {
        SDL_FreeSurface(surf);
        return;
    }

    IconRenderer icons;
    ThemeManager theme;
    theme.setMode(mode);

    TextEditor editor;
    UIManager ui;
    ui.setActions(UIActions{});
    ui.setOverlay(overlay);
    if (overlay == OverlayMode::ConfirmDelete) {
        ui.openDeleteConfirm(notes.activeNoteId(), doc.derivedTitle());
    }

    Insets insets{};
    insets.top = 28.0f * density;
    insets.bottom = 18.0f * density;
    if (withIme) {
        insets.imeBottom = 290.0f * density;
    }

    PerformanceMetrics metrics;
    metrics.setRendererInfo("SDL_SW_Preview", false, false);
    metrics.markStartupComplete(42.3);
    metrics.recordFrame(3.82, PerformanceMetrics::nowUs(), 34);
    metrics.recordFrame(4.11, PerformanceMetrics::nowUs(), 34);
    metrics.recordInputTimestampUs(PerformanceMetrics::nowUs() - 2400);
    metrics.recordFrame(3.95, PerformanceMetrics::nowUs(), 34);
    metrics.recordCacheStats(284, 18, 18);
    metrics.refreshMemoryUsage();

    if (withSelection) {
        doc.setSelection(23, 72, true);
    }

    ui.layout(w, h, density, insets, doc, notes, theme.isDark(), withDiagnostics, true);
    editor.setViewport(ui.editorViewport(), density, 20.0f * density, 18.0f * density);
    editor.setFontSizePx(static_cast<int>(16.0f * density));
    editor.setFocused(true, 1000);
    if (withSelection) {
        editor.update(0.016f, 1010, doc, text);
    } else {
        editor.resetBlink(1000);
    }

    // Warm text texture cache cleanly for accurate preview metrics
    ui.render(renderer, text, icons, editor, doc, notes, theme.colors(), metrics, withDiagnostics, withIme);
    metrics.recordCacheStats(text.cacheHits(), text.cacheMisses(), text.cacheEntries());
    if (withDiagnostics) {
        ui.render(renderer, text, icons, editor, doc, notes, theme.colors(), metrics, withDiagnostics, withIme);
    }

    saveBmp(surf, outPath);

    icons.clearCache();
    text.shutdown();
    renderer.shutdown();
    SDL_FreeSurface(surf);
}

} // namespace

int main(int argc, char* argv[]) {
    const std::string fontDir = (argc > 1) ? argv[1] : "app/src/main/assets/fonts";
    const std::string outDir = (argc > 2) ? argv[2] : "preview_out";
    std::filesystem::create_directories(outDir);

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    const std::string tmpStorage = outDir + "/tmp_notes";
    std::filesystem::remove_all(tmpStorage);
    NoteManager notes{FileStorage(tmpStorage)};
    notes.initialize();

    Document doc;
    doc.loadContent(
        "Architecture Notes\n"
        "\n"
        "Every control, icon, line of text, and overlay in C++ Notepad is rendered "
        "directly by the native C++17 graphics pipeline using SDL2, SDL_Renderer, "
        "and SDL_ttf with HarfBuzz shaping.\n"
        "\n"
        "Key engineering decisions:\n"
        "- Demand-driven SDL_WaitEventTimeout loop (near-zero idle CPU)\n"
        "- LRU texture cache for rendered UTF-8 lines\n"
        "- Pre-allocated SDL_Vertex geometry buffers for rounded UI\n"
        "- Atomic POSIX writes (temp file + fsync + rename)\n"
        "- Minimal Android InputConnection bridge for composing & Unicode\n"
        "\n"
        "Next step: profile frame pacing and RSS on target hardware.",
        true);
    notes.saveCurrentNote(doc);

    Document doc2;
    notes.newNote(doc2);
    doc2.loadContent("Release Checklist\n\nVerify arm64-v8a, armeabi-v7a, and x86_64 builds, "
                     "16KB page alignment, rotation state, and soft keyboard insets.", true);
    notes.saveCurrentNote(doc2);

    Document doc3;
    notes.newNote(doc3);
    doc3.loadContent("Reading List\n\nReal-Time Rendering, Designing Data-Intensive Applications, "
                     "and the FreeType/HarfBuzz shaping guides.", true);
    notes.saveCurrentNote(doc3);

    notes.openNote(notes.notes().back().id, doc);
    doc.setCaret(doc.text().size(), false, false);
    doc.insertText("\nAdded one more idea for testing.", true, false);

    // Phone viewport: 1080 x 2340 @ 2.75x density (~392dp x 851dp)
    constexpr int W = 1080;
    constexpr int H = 2340;
    constexpr float D = 2.75f;

    renderScene(outDir + "/01_light_editor.bmp", W, H, D, ThemeMode::Light, OverlayMode::None, false, false, false, fontDir, notes, doc);
    renderScene(outDir + "/02_dark_editor_hud.bmp", W, H, D, ThemeMode::Dark, OverlayMode::None, false, true, false, fontDir, notes, doc);
    renderScene(outDir + "/03_light_selection.bmp", W, H, D, ThemeMode::Light, OverlayMode::None, true, false, false, fontDir, notes, doc);
    doc.setCaret(doc.text().size(), false, false);
    renderScene(outDir + "/04_light_more_menu.bmp", W, H, D, ThemeMode::Light, OverlayMode::MoreMenu, false, false, false, fontDir, notes, doc);
    renderScene(outDir + "/05_dark_notes_sheet.bmp", W, H, D, ThemeMode::Dark, OverlayMode::NotesSheet, false, false, false, fontDir, notes, doc);
    renderScene(outDir + "/06_light_delete_dialog.bmp", W, H, D, ThemeMode::Light, OverlayMode::ConfirmDelete, false, false, false, fontDir, notes, doc);

    std::filesystem::remove_all(tmpStorage);
    SDL_Quit();
    return 0;
}
