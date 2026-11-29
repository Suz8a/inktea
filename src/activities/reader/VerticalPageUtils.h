#pragma once

#include <Epub/VerticalChapter.h>

#include "components/themes/BaseTheme.h"

class GfxRenderer;

// Geometry and marks on a drawn vertical page. originX/originY are where the page was drawn.
namespace VerticalPageUtils {
// Loads the page's glyphs: SD-card fonts keep one page's glyph set resident.
void loadGlyphs(GfxRenderer& renderer, int fontId, const VerticalPage& page);
// The screen cell a glyph occupies (a run covers the length of its text).
void glyphRect(const GfxRenderer& renderer, int fontId, const VerticalPage& page, size_t index, int originX,
               int originY, int& x, int& y, int& width, int& height);
// The glyph at a screen position, allowing a near miss of up to a cell; -1 for none.
int glyphAt(const GfxRenderer& renderer, int fontId, const VerticalPage& page, int x, int y, int originX, int originY);
// The saved highlights of a chapter that fall on this page, marked like horizontal ones.
void drawSavedHighlights(const GfxRenderer& renderer, int fontId, const VerticalPage& page, uint16_t spineIndex,
                         int originX, int originY);
}  // namespace VerticalPageUtils
