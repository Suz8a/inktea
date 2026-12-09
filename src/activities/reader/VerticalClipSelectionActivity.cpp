#include "VerticalClipSelectionActivity.h"

#include <Epub/VerticalChapter.h>
#include <Epub/blocks/VerticalTextBlock.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Utf8.h>

#include <algorithm>

#include "ClippingStore.h"
#include "MappedInputManager.h"
#include "ReaderUtils.h"
#include "VerticalPageUtils.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int kToolbarH = 56;
constexpr int kOutlineRadius = 8;
constexpr int kToolbarRadius = 14;
}  // namespace

VerticalClipSelectionActivity::VerticalClipSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                             const VerticalChapter& chapter, const uint16_t spineIndex,
                                                             const int fontId, const int originX, const int originY,
                                                             const int page, const int anchorGlyph)
    : Activity("VerticalClipSelection", renderer, mappedInput),
      chapter_(chapter),
      spineIndex_(spineIndex),
      fontId_(fontId),
      originX_(originX),
      originY_(originY),
      viewPage_(page) {
  if (anchorGlyph >= 0) {
    start_ = end_ = {page, anchorGlyph};
    hasSelection_ = startFixed_ = true;
  }
}

void VerticalClipSelectionActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

int VerticalClipSelectionActivity::ordinal(const Position& position) const {
  int count = position.glyph;
  for (int page = start_.page; page < position.page; ++page) {
    count += static_cast<int>(chapter_.page(page)->glyphs.size());
  }
  return count;
}

bool VerticalClipSelectionActivity::step(Position& position, const int delta) const {
  Position next = position;
  next.glyph += delta;
  const auto size = [this](const int page) { return static_cast<int>(chapter_.page(page)->glyphs.size()); };
  while (next.glyph >= size(next.page)) {
    if (next.page + 1 >= chapter_.pageCount()) return false;
    next.glyph -= size(next.page);
    ++next.page;
  }
  while (next.glyph < 0) {
    if (next.page == 0) return false;
    --next.page;
    next.glyph += size(next.page);
  }
  position = next;
  return true;
}

std::string VerticalClipSelectionActivity::selectedText() const {
  std::string text;
  if (!hasSelection_) return text;
  uint32_t paragraph = UINT32_MAX;
  for (Position at = start_; !(end_ < at);) {
    const VerticalPage& page = *chapter_.page(at.page);
    const VerticalGlyph& g = page.glyphs[static_cast<size_t>(at.glyph)];
    if (!VerticalParsedText::isImageMarker(g.codepoint)) {
      if (paragraph != UINT32_MAX && g.paragraphIndex != paragraph) text += '\n';
      paragraph = g.paragraphIndex;
      if (g.renderKind == VerticalGlyph::RotatedRun || g.renderKind == VerticalGlyph::UprightRun) {
        text += page.glyphTextStr(g);
      } else {
        utf8AppendCodepoint(g.codepoint, text);
      }
    }
    if (text.size() > CLIPPING_TEXT_MAX || !step(at, 1)) break;
  }
  return text;
}

bool VerticalClipSelectionActivity::setRange(const Position start, const Position end) {
  const Position previousStart = start_;
  const Position previousEnd = end_;
  start_ = start;
  end_ = end;
  if (end.page - start.page >= MAX_PAGES || selectedText().size() > CLIPPING_TEXT_MAX) {
    start_ = previousStart;
    end_ = previousEnd;
    notice_ = tr(STR_SELECTION_TOO_LONG);
    return false;
  }
  notice_.clear();
  return true;
}

void VerticalClipSelectionActivity::extendTo(const Position& target) {
  if (!hasSelection_) {
    start_ = end_ = target;
    hasSelection_ = startFixed_ = true;
  } else if (target < start_) {
    setRange(target, end_);
  } else if (end_ < target) {
    setRange(start_, target);
  } else if (ordinal(target) - ordinal(start_) < ordinal(end_) - ordinal(target)) {
    setRange(target, end_);
  } else {
    setRange(start_, target);
  }
  requestUpdate();
}

void VerticalClipSelectionActivity::moveEnd(const int characters, const int columns) {
  if (!hasSelection_) {
    start_ = end_ = {viewPage_, 0};
    hasSelection_ = true;
    requestUpdate();
    return;
  }
  Position next = end_;
  if (columns != 0) {
    // To the first character of the neighbouring column.
    const auto columnOf = [this](const Position& p) {
      return chapter_.page(p.page)->glyphs[static_cast<size_t>(p.glyph)].column;
    };
    const int page = next.page;
    const auto column = columnOf(next);
    while (step(next, columns) && next.page == page && columnOf(next) == column) {
    }
  } else if (!step(next, characters)) {
    return;
  }
  if (!startFixed_) {
    start_ = end_ = next;
  } else if (!(next < start_)) {
    setRange(start_, next);
  }
  viewPage_ = end_.page;
  requestUpdate();
}

void VerticalClipSelectionActivity::finishWith(const bool lookUp) {
  if (!hasSelection_) return;
  const VerticalPage& first = *chapter_.page(start_.page);
  const VerticalPage& last = *chapter_.page(end_.page);
  ClippingResult clip;
  clip.lookUp = lookUp;
  clip.text = selectedText();
  clip.sectionPage = static_cast<uint16_t>(start_.page);
  clip.endSectionPage = static_cast<uint16_t>(end_.page);
  clip.sectionPageCount = static_cast<uint16_t>(chapter_.pageCount());
  clip.startPageWordIndex = static_cast<uint16_t>(start_.glyph);
  clip.endPageWordIndex = static_cast<uint16_t>(end_.glyph);
  clip.wordCount = static_cast<uint16_t>(std::min(ordinal(end_) - ordinal(start_) + 1, 0xFFFF));
  clip.sourceStart = VerticalChapter::sourceStart(first.glyphs[static_cast<size_t>(start_.glyph)]);
  clip.sourceEnd = VerticalChapter::sourceEnd(last, last.glyphs[static_cast<size_t>(end_.glyph)]);
  ActivityResult result;
  result.isCancelled = false;
  result.data = std::move(clip);
  setResult(std::move(result));
  finish();
}

void VerticalClipSelectionActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void VerticalClipSelectionActivity::toolbarRect(int& x, int& y, int& width, int& height) const {
  int top = 0, right = 0, bottom = 0, left = 0;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  x = left + 8;
  width = renderer.getScreenWidth() - left - right - 16;
  height = kToolbarH;
  y = toolbarOnTop_ ? top + 8 : renderer.getScreenHeight() - bottom - 8 - height;
}

void VerticalClipSelectionActivity::loop() {
  // Swipes come first: a swipe to the right is also the system's back gesture, but vertical books
  // read right to left, so here it turns forward.
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Right) {
    const int next =
        std::clamp(viewPage_ + (swipe == MappedInputManager::SwipeDir::Right ? 1 : -1), 0, chapter_.pageCount() - 1);
    mappedInput.suppressNextBackRelease();
    if (next != viewPage_) {
      viewPage_ = next;
      requestUpdate();
    }
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    // Moves the toolbar off the text it covers.
    toolbarOnTop_ = swipe == MappedInputManager::SwipeDir::Up;
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    mappedInput.suppressNextBackRelease();
    cancel();
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    int barX = 0, barY = 0, barW = 0, barH = 0;
    toolbarRect(barX, barY, barW, barH);
    if (x >= barX && x < barX + barW && y >= barY && y < barY + barH) {
      const int button = (x - barX) * 3 / std::max(1, barW);
      if (button == 0) {
        finishWith(false);
      } else if (button == 1) {
        finishWith(true);
      } else {
        cancel();
      }
      return;
    }
    const VerticalPage* page = chapter_.page(viewPage_);
    if (!page) return;
    const int glyph = VerticalPageUtils::glyphAt(renderer, fontId_, *page, x, y, originX_, originY_);
    if (glyph >= 0) extendTo({viewPage_, glyph});
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    mappedInput.suppressNextConfirmRelease();
    if (!hasSelection_) {
      moveEnd(0, 0);
    } else if (!startFixed_) {
      startFixed_ = true;
      requestUpdate();
    } else {
      finishWith(false);
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    moveEnd(1, 0);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    moveEnd(-1, 0);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    moveEnd(0, 1);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    moveEnd(0, -1);
  }
}

// One rounded outline around the selected characters of each column. Filled blocks would ghost
// on e-ink.
void VerticalClipSelectionActivity::drawSelection(const VerticalPage& page) const {
  int column = -1;
  int left = 0, top = 0, right = 0, bottom = 0;
  const auto outline = [&]() {
    if (column < 0) return;
    renderer.drawRoundedRect(left - 2, top - 2, right - left + 4, bottom - top + 4, 2, kOutlineRadius, true);
    column = -1;
  };
  for (int i = 0; i < static_cast<int>(page.glyphs.size()); ++i) {
    const Position at{viewPage_, i};
    if (at < start_ || end_ < at) continue;
    int x = 0, y = 0, w = 0, h = 0;
    VerticalPageUtils::glyphRect(renderer, fontId_, page, static_cast<size_t>(i), originX_, originY_, x, y, w, h);
    const int glyphColumn = page.glyphs[static_cast<size_t>(i)].column;
    if (glyphColumn != column) {
      outline();
      column = glyphColumn;
      left = x;
      top = y;
      right = x + w;
      bottom = y + h;
      continue;
    }
    left = std::min(left, x);
    top = std::min(top, y);
    right = std::max(right, x + w);
    bottom = std::max(bottom, y + h);
  }
  outline();
}

void VerticalClipSelectionActivity::render(RenderLock&&) {
  const VerticalPage* page = chapter_.page(viewPage_);
  if (!page) return;
  VerticalPageUtils::loadGlyphs(renderer, fontId_, *page);
  renderer.clearScreen(ReaderUtils::readerBackgroundColor());
  VerticalTextBlock block(*page);
  block.render(renderer, fontId_, fontId_, originX_, originY_, ReaderUtils::readerForegroundBlack());
  VerticalPageUtils::drawSavedHighlights(renderer, fontId_, *page, spineIndex_, originX_, originY_);
  if (hasSelection_) drawSelection(*page);

  int x = 0, y = 0, width = 0, height = 0;
  toolbarRect(x, y, width, height);
  // inktea: the toolbar card uses the 16 px card radius.
  const int toolbarRadius = UITheme::isInktea() ? 16 : kToolbarRadius;
  renderer.fillRoundedRect(x, y, width, height, toolbarRadius, Color::White);
  renderer.drawRoundedRect(x, y, width, height, 2, toolbarRadius, true);
  const char* labels[] = {tr(STR_HIGHLIGHT), tr(STR_LOOKUP_SHORT), tr(STR_CANCEL)};
  const int cell = width / 3;
  const int textY = y + (height - renderer.getLineHeight(UI_12_FONT_ID)) / 2;
  for (int i = 0; i < 3; ++i) {
    if (i > 0) renderer.drawLine(x + i * cell, y, x + i * cell, y + height - 1, true);
    const int textW = renderer.getTextWidth(UI_12_FONT_ID, labels[i], EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, x + i * cell + (cell - textW) / 2, textY, labels[i], true, EpdFontFamily::BOLD);
  }
  if (!notice_.empty()) {
    const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
    const int noteY = toolbarOnTop_ ? y + height + 4 : y - lineH - 8;
    renderer.fillRect(x, noteY, width, lineH + 4, false);
    renderer.drawCenteredText(UI_10_FONT_ID, noteY + 2, notice_.c_str());
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
