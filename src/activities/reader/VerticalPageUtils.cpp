#include "VerticalPageUtils.h"

#include <GfxRenderer.h>
#include <Utf8.h>

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <string>

#include "ClippingStore.h"

namespace VerticalPageUtils {
namespace {
bool isRun(const VerticalGlyph& g) {
  return g.renderKind == VerticalGlyph::RotatedRun || g.renderKind == VerticalGlyph::UprightRun;
}

// The column's left edge: punctuation is drawn shifted inside its cell, so an unshifted
// character of the same column says where the cells are.
int columnLeft(const VerticalPage& page, const VerticalGlyph& glyph) {
  int left = INT_MAX;
  for (const VerticalGlyph& g : page.glyphs) {
    if (g.column == glyph.column && g.renderKind == VerticalGlyph::Upright)
      left = std::min(left, static_cast<int>(g.x));
  }
  return left == INT_MAX ? glyph.x : left;
}
}  // namespace

void loadGlyphs(GfxRenderer& renderer, const int fontId, const VerticalPage& page) {
  std::string text;
  text.reserve(page.glyphs.size() * 3);
  for (const VerticalGlyph& g : page.glyphs) {
    if (VerticalParsedText::isImageMarker(g.codepoint)) continue;
    if (isRun(g)) {
      text += page.glyphTextStr(g);
    } else {
      utf8AppendCodepoint(g.codepoint, text);
      if (g.textId != VerticalGlyph::NO_TEXT) text += page.glyphTextStr(g);
    }
  }
  renderer.ensureSdCardFontReady(fontId, text.c_str(), 0x03);
}

void glyphRect(const GfxRenderer& renderer, const int fontId, const VerticalPage& page, const size_t index,
               const int originX, const int originY, int& x, int& y, int& width, int& height) {
  const VerticalGlyph& g = page.glyphs[index];
  const int cellPx = std::max(1, verticalCellPx(renderer, fontId));
  x = originX + columnLeft(page, g);
  y = originY + g.y;
  width = cellPx;
  height = cellPx;
  if (index + 1 < page.glyphs.size() && page.glyphs[index + 1].column == g.column && page.glyphs[index + 1].y > g.y) {
    // Up to the next character in the column, so a highlight has no holes.
    height = std::min<int>(page.glyphs[index + 1].y - g.y, isRun(g) ? INT_MAX : cellPx * 3 / 2);
  } else if (isRun(g)) {
    height = std::max(cellPx, renderer.getTextWidth(fontId, page.glyphText(g)));
  }
}

int glyphAt(const GfxRenderer& renderer, const int fontId, const VerticalPage& page, const int px, const int py,
            const int originX, const int originY) {
  const int cellPx = std::max(1, verticalCellPx(renderer, fontId));
  int hit = -1;
  int bestDistance = INT_MAX;
  for (size_t i = 0; i < page.glyphs.size(); ++i) {
    if (VerticalParsedText::isImageMarker(page.glyphs[i].codepoint)) continue;
    int x = 0, y = 0, w = 0, h = 0;
    glyphRect(renderer, fontId, page, i, originX, originY, x, y, w, h);
    // Distance outside the cell along each axis; 0 when inside it.
    const int dx = std::max({x - px, 0, px - (x + w - 1)});
    const int dy = std::max({y - py, 0, py - (y + h - 1)});
    if (dx + dy < bestDistance) {
      bestDistance = dx + dy;
      hit = static_cast<int>(i);
      if (bestDistance == 0) break;
    }
  }
  return bestDistance <= cellPx / 2 ? hit : -1;
}

void drawSavedHighlights(const GfxRenderer& renderer, const int fontId, const VerticalPage& page,
                         const uint16_t spineIndex, const int originX, const int originY) {
  if (page.glyphs.empty() || !CLIPPINGS.hasClippings() || renderer.getRenderMode() != GfxRenderer::BW) return;
  for (const Clipping& clipping : CLIPPINGS.getClippings()) {
    if (clipping.spineIndex != spineIndex || !clippingHasSourceRange(clipping)) continue;
    for (size_t i = 0; i < page.glyphs.size(); ++i) {
      const VerticalGlyph& g = page.glyphs[i];
      if (VerticalParsedText::isImageMarker(g.codepoint)) continue;
      if (VerticalChapter::sourceStart(g) >= clipping.sourceEnd ||
          VerticalChapter::sourceEnd(page, g) <= clipping.sourceStart) {
        continue;
      }
      int x = 0, y = 0, w = 0, h = 0;
      glyphRect(renderer, fontId, page, i, originX, originY, x, y, w, h);
      // Only the ink dots of the light-gray marker, as horizontal highlights are drawn.
      const int right = std::min(x + w, renderer.getScreenWidth());
      const int bottom = std::min(y + h, renderer.getScreenHeight());
      for (int dotY = (std::max(0, y) + 1) & ~1; dotY < bottom; dotY += 2) {
        for (int dotX = (std::max(0, x) + 1) & ~1; dotX < right; dotX += 2) renderer.drawPixel(dotX, dotY);
      }
    }
  }
}
}  // namespace VerticalPageUtils
