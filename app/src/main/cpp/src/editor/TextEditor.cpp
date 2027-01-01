#include "editor/TextEditor.hpp"

#include "editor/Utf8.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace notepad {

void TextEditor::setViewport(const RectF& viewport, float density, float horizontalPaddingPx, float verticalPaddingPx) {
    viewport_ = viewport;
    density_ = std::max(0.5f, density);
    padX_ = horizontalPaddingPx;
    padY_ = verticalPaddingPx;
    clampScroll();
}

void TextEditor::setFontSizePx(int fontSizePx) noexcept {
    const int clamped = std::clamp(fontSizePx, 10, 72);
    if (clamped != fontSizePx_) {
        fontSizePx_ = clamped;
        layoutFontSize_ = -1;
    }
}

void TextEditor::setFocused(bool focused, uint64_t nowMs) noexcept {
    focused_ = focused;
    if (focused_) {
        resetBlink(nowMs);
    } else {
        cursorVisible_ = false;
    }
}

void TextEditor::resetBlink(uint64_t nowMs) noexcept {
    cursorVisible_ = true;
    lastBlinkToggleMs_ = nowMs;
}

uint32_t TextEditor::nextBlinkDelayMs(uint64_t nowMs) const noexcept {
    if (!focused_) {
        return 0;
    }
    const uint64_t elapsed = (nowMs >= lastBlinkToggleMs_) ? (nowMs - lastBlinkToggleMs_) : 0;
    if (elapsed >= kBlinkIntervalMs) {
        return 1;
    }
    return static_cast<uint32_t>(kBlinkIntervalMs - elapsed);
}

bool TextEditor::isAnimating() const noexcept {
    return std::fabs(scrollVelocity_) > 12.0f || scrollbarAlpha_ > 0.01f;
}

bool TextEditor::update(float dtSeconds, uint64_t nowMs, const Document& doc, TextRenderer& text) {
    bool needsRedraw = false;
    ensureLayout(doc, text);

    // Cursor blinking
    if (focused_ && !doc.hasSelection()) {
        if (nowMs >= lastBlinkToggleMs_ && (nowMs - lastBlinkToggleMs_) >= kBlinkIntervalMs) {
            cursorVisible_ = !cursorVisible_;
            lastBlinkToggleMs_ = nowMs;
            needsRedraw = true;
        }
    } else if (doc.hasSelection() && cursorVisible_) {
        cursorVisible_ = false;
        needsRedraw = true;
    }

    // Smooth inertial fling scroll
    if (std::fabs(scrollVelocity_) > 12.0f) {
        const float prev = scrollY_;
        scrollY_ += scrollVelocity_ * dtSeconds;
        clampScroll();
        if (std::fabs(scrollY_ - prev) < 0.05f) {
            scrollVelocity_ = 0.0f;
        } else {
            const float damping = std::exp(-5.2f * dtSeconds);
            scrollVelocity_ *= damping;
            scrollbarAlpha_ = 1.0f;
        }
        needsRedraw = true;
    } else {
        scrollVelocity_ = 0.0f;
        if (scrollbarAlpha_ > 0.0f) {
            scrollbarAlpha_ = std::max(0.0f, scrollbarAlpha_ - dtSeconds * 1.4f);
            needsRedraw = true;
        }
    }

    return needsRedraw;
}

float TextEditor::maxScrollY() const noexcept {
    const float total = contentHeight_ + padY_ * 2.0f;
    // Allow slight comfortable bottom breathing room.
    const float extraBottom = std::min(viewport_.h * 0.25f, lineHeight_ * 3.0f);
    const float avail = viewport_.h;
    return std::max(0.0f, total + extraBottom - avail);
}

void TextEditor::clampScroll() noexcept {
    scrollY_ = std::clamp(scrollY_, 0.0f, maxScrollY());
}

void TextEditor::setScrollY(float y) noexcept {
    scrollY_ = y;
    clampScroll();
    scrollbarAlpha_ = 1.0f;
}

void TextEditor::scrollBy(float deltaY) noexcept {
    const float prev = scrollY_;
    scrollY_ += deltaY;
    clampScroll();
    if (std::fabs(scrollY_ - prev) > 0.01f) {
        scrollbarAlpha_ = 1.0f;
    }
}

void TextEditor::addScrollVelocity(float velocityPxPerSec) noexcept {
    scrollVelocity_ = std::clamp(velocityPxPerSec, -4800.0f, 4800.0f);
    scrollbarAlpha_ = 1.0f;
}

void TextEditor::ensureLayout(const Document& doc, TextRenderer& text) {
    const float wrapW = std::max(80.0f, viewport_.w - padX_ * 2.0f);
    if (layoutDocVersion_ == doc.version() &&
        std::fabs(layoutWrapWidth_ - wrapW) < 0.5f &&
        layoutFontSize_ == fontSizePx_ &&
        !lines_.empty()) {
        return;
    }
    rebuildLayout(doc, text);
}

void TextEditor::rebuildLayout(const Document& doc, TextRenderer& text) {
    lines_.clear();
    const float wrapW = std::max(80.0f, viewport_.w - padX_ * 2.0f);
    const FontMetrics fm = text.metrics(FontRole::Body, fontSizePx_);

    // Generous readable line height (~1.56x font size) for clean editorial feel.
    lineHeight_ = std::max(static_cast<float>(fm.lineSkip), std::round(static_cast<float>(fontSizePx_) * 1.56f));
    textOffsetY_ = std::round((lineHeight_ - static_cast<float>(fm.height)) * 0.5f);

    const std::string& full = doc.text();
    const size_t paraCount = doc.lineCount();
    float curY = 0.0f;

    for (size_t p = 0; p < paraCount; ++p) {
        const size_t paraStart = doc.lineStarts()[p];
        const std::string_view para = doc.lineView(p);
        if (para.empty()) {
            lines_.push_back(VisualLine{p, paraStart, paraStart, curY});
            curY += lineHeight_;
            continue;
        }

        size_t pos = 0;
        while (pos < para.size()) {
            const std::string_view remaining = para.substr(pos);
            if (static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_, remaining)) <= wrapW) {
                lines_.push_back(VisualLine{p, paraStart + pos, paraStart + para.size(), curY});
                curY += lineHeight_;
                break;
            }

            // Binary search for largest codepoint boundary that fits within wrapW.
            size_t lo = pos;
            size_t hi = para.size();
            size_t fitEnd = utf8::nextCharBoundary(para, pos);
            while (lo < hi) {
                size_t mid = lo + (hi - lo + 1) / 2;
                mid = utf8::snapToBoundary(para, mid);
                if (mid <= lo) {
                    mid = utf8::nextCharBoundary(para, lo);
                }
                const float w = static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_, para.substr(pos, mid - pos)));
                if (w <= wrapW) {
                    fitEnd = mid;
                    lo = mid;
                } else {
                    if (mid == hi) {
                        break;
                    }
                    hi = utf8::prevCharBoundary(para, mid);
                }
            }

            if (fitEnd <= pos) {
                fitEnd = utf8::nextCharBoundary(para, pos);
            }

            // Prefer wrapping cleanly at the last whitespace boundary inside the fitted span.
            size_t wrapEnd = fitEnd;
            if (fitEnd < para.size()) {
                size_t scan = fitEnd;
                while (scan > pos) {
                    size_t prev = utf8::prevCharBoundary(para, scan);
                    size_t tmp = prev;
                    const uint32_t cp = utf8::decodeNext(para, tmp);
                    if (cp == ' ' || cp == '\t') {
                        wrapEnd = scan; // include trailing space on this visual line
                        break;
                    }
                    scan = prev;
                }
            }

            lines_.push_back(VisualLine{p, paraStart + pos, paraStart + wrapEnd, curY});
            curY += lineHeight_;
            pos = wrapEnd;
        }
    }

    if (lines_.empty()) {
        lines_.push_back(VisualLine{0, 0, 0, 0.0f});
        curY = lineHeight_;
    }

    contentHeight_ = curY;
    layoutDocVersion_ = doc.version();
    layoutWrapWidth_ = wrapW;
    layoutFontSize_ = fontSizePx_;
    (void)full;
    clampScroll();
}

size_t TextEditor::visualLineForOffset(size_t byteOffset) const noexcept {
    if (lines_.empty()) {
        return 0;
    }
    for (size_t i = 0; i < lines_.size(); ++i) {
        const auto& vl = lines_[i];
        if (byteOffset < vl.byteEnd) {
            return i;
        }
        if (byteOffset == vl.byteEnd) {
            // If next visual line is a soft wrap continuation of the same paragraph, place caret at end
            // unless we're at the very last line.
            if (i + 1 < lines_.size() && lines_[i + 1].paragraphIndex == vl.paragraphIndex) {
                continue;
            }
            return i;
        }
    }
    return lines_.size() - 1;
}

RectF TextEditor::caretRect(const Document& doc, TextRenderer& text, size_t byteOffset) {
    ensureLayout(doc, text);
    const size_t clamped = std::min(byteOffset, doc.text().size());
    const size_t vIdx = visualLineForOffset(clamped);
    const VisualLine& vl = lines_[vIdx];
    const size_t relLen = (clamped > vl.byteStart) ? (clamped - vl.byteStart) : 0;
    const std::string_view prefix = std::string_view(doc.text()).substr(vl.byteStart, relLen);
    const float caretX = viewport_.x + padX_ + static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_, prefix));
    const float caretY = viewport_.y + padY_ + vl.yOffset - scrollY_;
    const float caretW = std::max(1.8f, 2.0f * density_);
    return RectF{caretX, caretY + 2.0f * density_, caretW, lineHeight_ - 4.0f * density_};
}

void TextEditor::ensureCaretVisible(const Document& doc, TextRenderer& text) {
    ensureLayout(doc, text);
    const RectF cr = caretRect(doc, text, doc.caret());
    const float topBound = viewport_.y + padY_ * 0.5f;
    const float bottomBound = viewport_.bottom() - padY_ * 0.65f;
    if (cr.y < topBound) {
        scrollY_ -= (topBound - cr.y);
    } else if (cr.bottom() > bottomBound) {
        scrollY_ += (cr.bottom() - bottomBound);
    }
    clampScroll();
}

RectF TextEditor::selectionAnchorRect(const Document& doc, TextRenderer& text) {
    const TextRange sel = doc.selectionRange();
    if (sel.empty()) {
        return caretRect(doc, text, doc.caret());
    }
    const RectF a = caretRect(doc, text, sel.start);
    const RectF b = caretRect(doc, text, sel.end);
    const float topY = std::min(a.y, b.y);
    const float botY = std::max(a.bottom(), b.bottom());
    const float midX = (a.y == b.y) ? ((a.x + b.x) * 0.5f) : (viewport_.x + viewport_.w * 0.5f);
    return RectF{midX, topY, 1.0f, botY - topY};
}

size_t TextEditor::offsetAtPoint(float x, float y, const Document& doc, TextRenderer& text) {
    ensureLayout(doc, text);
    const float localY = y - viewport_.y - padY_ + scrollY_;
    const float localX = x - viewport_.x - padX_;

    if (localY <= 0.0f) {
        return 0;
    }
    size_t vIdx = lines_.size() - 1;
    for (size_t i = 0; i < lines_.size(); ++i) {
        if (localY >= lines_[i].yOffset && localY < lines_[i].yOffset + lineHeight_) {
            vIdx = i;
            break;
        }
    }
    const VisualLine& vl = lines_[vIdx];
    const std::string_view lineStr = std::string_view(doc.text()).substr(vl.byteStart, vl.byteEnd - vl.byteStart);
    const size_t rel = text.offsetForX(FontRole::Body, fontSizePx_, lineStr, localX);
    return vl.byteStart + rel;
}

TextEditor::DragHandle TextEditor::hitTestHandle(float x, float y, const Document& doc, TextRenderer& text) {
    if (!doc.hasSelection()) {
        return DragHandle::None;
    }
    const TextRange sel = doc.selectionRange();
    const RectF startRect = caretRect(doc, text, sel.start);
    const RectF endRect = caretRect(doc, text, sel.end);
    const float hitR = 24.0f * density_;

    const float sCx = startRect.x;
    const float sCy = startRect.bottom() + 9.0f * density_;
    const float eCx = endRect.x;
    const float eCy = endRect.bottom() + 9.0f * density_;

    if (std::hypot(x - sCx, y - sCy) <= hitR) {
        return DragHandle::Start;
    }
    if (std::hypot(x - eCx, y - eCy) <= hitR) {
        return DragHandle::End;
    }
    return DragHandle::None;
}

void TextEditor::startHandleDrag(DragHandle handle, const Document& doc) {
    activeHandle_ = handle;
    const TextRange sel = doc.selectionRange();
    handleFixedAnchor_ = (handle == DragHandle::Start) ? sel.end : sel.start;
}

void TextEditor::updateHandleDrag(float x, float y, Document& doc, TextRenderer& text) {
    if (activeHandle_ == DragHandle::None) {
        return;
    }
    const float adjY = y - 16.0f * density_;
    const size_t target = offsetAtPoint(x, adjY, doc, text);
    doc.setSelection(handleFixedAnchor_, target, true);
    ensureCaretVisible(doc, text);
}

void TextEditor::moveCaretVertical(int direction, bool extendSelection, Document& doc, TextRenderer& text) {
    ensureLayout(doc, text);
    const size_t curOffset = doc.caret();
    const size_t vIdx = visualLineForOffset(curOffset);
    const RectF curRect = caretRect(doc, text, curOffset);
    if (preferredCaretX_ < 0.0f) {
        preferredCaretX_ = curRect.x;
    }

    int targetLine = static_cast<int>(vIdx) + direction;
    if (targetLine < 0) {
        doc.setCaret(0, extendSelection);
        preferredCaretX_ = -1.0f;
        return;
    }
    if (targetLine >= static_cast<int>(lines_.size())) {
        doc.setCaret(doc.text().size(), extendSelection);
        preferredCaretX_ = -1.0f;
        return;
    }

    const VisualLine& vl = lines_[static_cast<size_t>(targetLine)];
    const std::string_view lineStr = std::string_view(doc.text()).substr(vl.byteStart, vl.byteEnd - vl.byteStart);
    const size_t rel = text.offsetForX(FontRole::Body, fontSizePx_, lineStr, preferredCaretX_ - (viewport_.x + padX_));
    doc.setCaret(vl.byteStart + rel, extendSelection);
    ensureCaretVisible(doc, text);
}

void TextEditor::selectWordAt(float x, float y, Document& doc, TextRenderer& text) {
    const size_t pos = offsetAtPoint(x, y, doc, text);
    const size_t s = utf8::findWordStart(doc.text(), pos);
    const size_t e = utf8::findWordEnd(doc.text(), pos);
    if (e > s) {
        doc.setSelection(s, e, true);
    } else {
        doc.setCaret(pos, false);
    }
}

void TextEditor::selectLineAt(float x, float y, Document& doc, TextRenderer& text) {
    const size_t pos = offsetAtPoint(x, y, doc, text);
    const size_t lineIdx = doc.lineOfOffset(pos);
    const size_t start = doc.lineStarts()[lineIdx];
    const size_t end = start + doc.lineView(lineIdx).size();
    doc.setSelection(start, end, true);
}

void TextEditor::render(Renderer& renderer, TextRenderer& text, const Document& doc, const ThemeColors& theme) {
    ensureLayout(doc, text);
    renderer.setClipRect(viewport_);

    const std::string& fullText = doc.text();
    const TextRange sel = doc.selectionRange();
    const TextRange comp = doc.composingRange();

    // Empty-state placeholder
    if (doc.empty()) {
        const float px = viewport_.x + padX_;
        const float py = viewport_.y + padY_ + textOffsetY_ - scrollY_;
        text.drawText(renderer, FontRole::Body, fontSizePx_,
                      "Start writing...", px, py, theme.placeholderText);
    } else {
        const float firstVisibleY = scrollY_ - padY_ - lineHeight_;
        const float lastVisibleY = scrollY_ + viewport_.h + lineHeight_;

        for (const auto& vl : lines_) {
            if (vl.yOffset + lineHeight_ < firstVisibleY) {
                continue;
            }
            if (vl.yOffset > lastVisibleY) {
                break;
            }
            const float drawX = viewport_.x + padX_;
            const float lineTopY = viewport_.y + padY_ + vl.yOffset - scrollY_;
            const std::string_view lineView = std::string_view(fullText).substr(vl.byteStart, vl.byteEnd - vl.byteStart);

            // Selection highlight for this visual line
            if (!sel.empty()) {
                const size_t s0 = std::max(sel.start, vl.byteStart);
                const size_t s1 = std::min(sel.end, vl.byteEnd);
                const bool selectsNewline = (sel.end > vl.byteEnd) && (sel.start <= vl.byteEnd);
                if (s1 > s0 || selectsNewline) {
                    const float xStart = drawX + static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_,
                                                                                       std::string_view(fullText).substr(vl.byteStart, (s0 > vl.byteStart ? s0 - vl.byteStart : 0))));
                    float xEnd = drawX + static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_,
                                                                              std::string_view(fullText).substr(vl.byteStart, (std::max(s0, s1) > vl.byteStart ? std::max(s0, s1) - vl.byteStart : 0))));
                    if (selectsNewline && s1 == s0) {
                        xEnd += 8.0f * density_;
                    }
                    renderer.fillRect(RectF{xStart, lineTopY + 1.0f * density_, std::max(4.0f * density_, xEnd - xStart), lineHeight_ - 2.0f * density_},
                                      theme.selectionFill);
                }
            }

            // Text line draw
            if (!lineView.empty()) {
                text.drawText(renderer, FontRole::Body, fontSizePx_, lineView, drawX, lineTopY + textOffsetY_, theme.primaryText);
            }

            // IME composing underline
            if (!comp.empty()) {
                const size_t c0 = std::max(comp.start, vl.byteStart);
                const size_t c1 = std::min(comp.end, vl.byteEnd);
                if (c1 > c0) {
                    const float x0 = drawX + static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_,
                                                                                   std::string_view(fullText).substr(vl.byteStart, c0 - vl.byteStart)));
                    const float x1 = drawX + static_cast<float>(text.measureWidth(FontRole::Body, fontSizePx_,
                                                                                   std::string_view(fullText).substr(vl.byteStart, c1 - vl.byteStart)));
                    const float uy = lineTopY + textOffsetY_ + static_cast<float>(fontSizePx_) * 1.18f;
                    renderer.fillRect(RectF{x0, uy, std::max(2.0f, x1 - x0), std::max(1.5f, 1.8f * density_)},
                                      theme.composingUnderline);
                }
            }
        }
    }

    // Selection handles (teardrop/circle knobs at selection bounds)
    if (!sel.empty() && focused_) {
        const RectF sRect = caretRect(doc, text, sel.start);
        const RectF eRect = caretRect(doc, text, sel.end);
        const float handleR = 6.5f * density_;
        const float stemW = std::max(1.8f, 2.0f * density_);

        renderer.fillRect(RectF{sRect.x - stemW * 0.5f, sRect.y, stemW, sRect.h + handleR * 0.8f}, theme.accent);
        renderer.fillCircle(sRect.x, sRect.bottom() + handleR * 0.9f, handleR, theme.accent);

        renderer.fillRect(RectF{eRect.x - stemW * 0.5f, eRect.y, stemW, eRect.h + handleR * 0.8f}, theme.accent);
        renderer.fillCircle(eRect.x, eRect.bottom() + handleR * 0.9f, handleR, theme.accent);
    }

    // Caret
    if (focused_ && !doc.hasSelection() && cursorVisible_) {
        const RectF cr = caretRect(doc, text, doc.caret());
        renderer.fillRoundedRect(cr, cr.w * 0.45f, theme.cursor);
    }

    // Subtle floating scrollbar thumb when overflowing & scrolling
    const float maxScroll = maxScrollY();
    if (maxScroll > 1.0f && scrollbarAlpha_ > 0.01f) {
        const float trackMargin = 4.0f * density_;
        const float trackH = std::max(24.0f, viewport_.h - trackMargin * 2.0f);
        const float totalContent = viewport_.h + maxScroll;
        const float thumbH = std::max(28.0f * density_, trackH * (viewport_.h / totalContent));
        const float thumbY = viewport_.y + trackMargin + (scrollY_ / maxScroll) * (trackH - thumbH);
        const float thumbW = 4.0f * density_;
        const float thumbX = viewport_.right() - thumbW - 4.0f * density_;
        const uint8_t a = static_cast<uint8_t>(static_cast<float>(theme.scrollbarThumb.a) * scrollbarAlpha_);
        renderer.fillRoundedRect(RectF{thumbX, thumbY, thumbW, thumbH}, thumbW * 0.5f, theme.scrollbarThumb.withAlpha(a));
    }

    renderer.clearClipRect();
    (void)selectionToolbarVisible_;
}

} // namespace notepad
