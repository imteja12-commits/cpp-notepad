#pragma once

#include "core/ThemeManager.hpp"
#include "core/Types.hpp"
#include "editor/Document.hpp"
#include "graphics/Renderer.hpp"
#include "graphics/TextRenderer.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace notepad {

struct VisualLine {
    size_t paragraphIndex{0};
    size_t byteStart{0};
    size_t byteEnd{0};
    float yOffset{0.0f};
};

class TextEditor {
public:
    TextEditor() = default;

    void setViewport(const RectF& viewport, float density, float horizontalPaddingPx, float verticalPaddingPx);
    void setFontSizePx(int fontSizePx) noexcept;
    int fontSizePx() const noexcept { return fontSizePx_; }

    void setFocused(bool focused, uint64_t nowMs) noexcept;
    bool isFocused() const noexcept { return focused_; }
    void resetBlink(uint64_t nowMs) noexcept;
    bool isCursorVisible() const noexcept { return cursorVisible_; }
    uint32_t nextBlinkDelayMs(uint64_t nowMs) const noexcept;
    bool update(float dtSeconds, uint64_t nowMs, const Document& doc, TextRenderer& text);

    // Scrolling & inertia
    float scrollY() const noexcept { return scrollY_; }
    void setScrollY(float y) noexcept;
    void scrollBy(float deltaY) noexcept;
    void addScrollVelocity(float velocityPxPerSec) noexcept;
    void stopScrollInertia() noexcept { scrollVelocity_ = 0.0f; }
    bool isAnimating() const noexcept;
    void ensureCaretVisible(const Document& doc, TextRenderer& text);
    void setSelectionToolbarVisible(bool visible) noexcept { selectionToolbarVisible_ = visible; }
    RectF selectionAnchorRect(const Document& doc, TextRenderer& text);

    // Hit-testing & caret geometry
    void ensureLayout(const Document& doc, TextRenderer& text);
    size_t offsetAtPoint(float x, float y, const Document& doc, TextRenderer& text);
    RectF caretRect(const Document& doc, TextRenderer& text, size_t byteOffset);

    // Touch selection handles
    enum class DragHandle { None, Start, End };
    DragHandle hitTestHandle(float x, float y, const Document& doc, TextRenderer& text);
    void startHandleDrag(DragHandle handle, const Document& doc);
    void updateHandleDrag(float x, float y, Document& doc, TextRenderer& text);
    void endHandleDrag() noexcept { activeHandle_ = DragHandle::None; }
    bool isDraggingHandle() const noexcept { return activeHandle_ != DragHandle::None; }

    // Vertical arrow navigation across wrapped visual lines
    void moveCaretVertical(int direction, bool extendSelection, Document& doc, TextRenderer& text);

    // Double / triple tap helpers
    void selectWordAt(float x, float y, Document& doc, TextRenderer& text);
    void selectLineAt(float x, float y, Document& doc, TextRenderer& text);

    // Rendering
    void render(Renderer& renderer, TextRenderer& text, const Document& doc, const ThemeColors& theme);

    float lineHeightPx() const noexcept { return lineHeight_; }
    float maxScrollY() const noexcept;
    float contentHeightPx() const noexcept { return contentHeight_; }
    const RectF& viewport() const noexcept { return viewport_; }

private:
    size_t visualLineForOffset(size_t byteOffset) const noexcept;
    void rebuildLayout(const Document& doc, TextRenderer& text);
    void clampScroll() noexcept;

    RectF viewport_{};
    float density_{1.0f};
    float padX_{20.0f};
    float padY_{18.0f};
    int fontSizePx_{16};
    float lineHeight_{26.0f};
    float textOffsetY_{0.0f};
    float contentHeight_{0.0f};

    std::vector<VisualLine> lines_;
    uint64_t layoutDocVersion_{0};
    float layoutWrapWidth_{-1.0f};
    int layoutFontSize_{-1};

    float scrollY_{0.0f};
    float scrollVelocity_{0.0f};
    float scrollbarAlpha_{0.0f};
    float preferredCaretX_{-1.0f};

    bool focused_{true};
    bool cursorVisible_{true};
    bool selectionToolbarVisible_{false};
    uint64_t lastBlinkToggleMs_{0};
    static constexpr uint64_t kBlinkIntervalMs = 530;

    DragHandle activeHandle_{DragHandle::None};
    size_t handleFixedAnchor_{0};
};

} // namespace notepad
