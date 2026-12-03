#pragma once

#include <cstdint>

class GfxRenderer;

// The default Home covers (boards CovSheet, CovHome*): six covers drawn in code, 148 x 224 px, no bitmaps.
// `style` is CrossPointSettings::HOME_COVER_STYLE. Draws inside the box at (boxX, boxY); the caller adds the
// rounded 1 px frame and masks the corners.
void drawInkteaDefaultCover(const GfxRenderer& renderer, int boxX, int boxY, uint8_t style, const char* title,
                            const char* author);

// The part of the Home cover buffer key that depends on the cover: 0 for the book's own cover, else 1 + style.
uint8_t inkteaHomeCoverKey();
