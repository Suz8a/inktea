#include "InkteaDefaultCover.h"

#include <Epub/Kinsoku.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Utf8.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "CrossPointSettings.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
#include "fontIds.h"

// Geometry follows the canvas boards CovSheet and CovHome*: a 148 x 224 box whose 1 px border the caller draws,
// so every offset below is measured from the inside of that border (kInnerW x kInnerH).
namespace {
constexpr int kInnerW = 146;
constexpr int kInnerH = 222;
constexpr int kTitleCell = 25;   // vertical title: one em of the 25 px font
constexpr int kAuthorCell = 17;  // vertical author: one em of the 17 px font
constexpr int kBandW = 44;       // Pattern: width of the wave band
constexpr int kBandRows = 34;
constexpr int kColumnChars = 7;  // vertical title characters per column

bool isJapanese(const std::string& text) {
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  while (uint32_t cp = utf8NextCodepoint(&p)) {
    if ((cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x3400 && cp <= 0x9FFF) || (cp >= 0xFF66 && cp <= 0xFF9F)) return true;
  }
  return false;
}

// First character worth a whole cover: skips spaces, quotes, brackets and other punctuation.
uint32_t firstGlyph(const char* text) {
  const auto* p = reinterpret_cast<const unsigned char*>(text);
  while (uint32_t cp = utf8NextCodepoint(&p)) {
    const bool ascii = cp < 0x80;
    if (ascii ? (std::isalnum(static_cast<int>(cp)) != 0)
              : !((cp >= 0x2000 && cp <= 0x206F) || (cp >= 0x3000 && cp <= 0x3004) || (cp >= 0x3008 && cp <= 0x3020) ||
                  (cp >= 0xFF01 && cp <= 0xFF0F) || (cp >= 0xFF3B && cp <= 0xFF40) || (cp >= 0xFF5B && cp <= 0xFF65) ||
                  cp == 0xA0 || cp == 0xAB || cp == 0xBB)) {
      return (cp >= 'a' && cp <= 'z') ? cp - 32 : cp;
    }
  }
  return 0;
}

std::string codepointsToUtf8(const uint32_t cp) {
  std::string s;
  if (cp < 0x80) {
    s += static_cast<char>(cp);
  } else if (cp < 0x800) {
    s += static_cast<char>(0xC0 | (cp >> 6));
    s += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    s += static_cast<char>(0xE0 | (cp >> 12));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    s += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    s += static_cast<char>(0xF0 | (cp >> 18));
    s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    s += static_cast<char>(0x80 | (cp & 0x3F));
  }
  return s;
}

// One upright cell of a vertical column: punctuation and small kana take the vertical forms of the reader.
void drawVerticalChar(const GfxRenderer& renderer, const int fontId, const int cellLeft, const int cellTop,
                      const int cell, const uint32_t cp, const EpdFontFamily::Style style) {
  const int shift = Kinsoku::verticalShiftType(cp);
  if (Kinsoku::needsVerticalRotation(cp) || shift == 2 || shift == 3 || shift == 4) {
    renderer.drawCharVerticalRotatedInCell(fontId, cellLeft, cellTop, cell, cp, shift, true, style);
  } else if (shift == 1 || Kinsoku::isSmallKana(cp)) {
    renderer.drawCharVerticalCornerTopRight(fontId, cellLeft, cellTop, cell, cp, true, style);
  } else {
    const std::string glyph = codepointsToUtf8(cp);
    const int width = renderer.getTextWidth(fontId, glyph.c_str(), style);
    renderer.drawText(fontId, cellLeft + (cell - width) / 2, cellTop + (cell - renderer.getLineHeight(fontId)) / 2,
                      glyph.c_str(), true, style);
  }
}

// Vertical text, top to bottom, `maxChars` per column, columns running right to left from `rightX`.
// A text that does not fit ends with an ellipsis. Returns the number of columns used. `bottom` > 0 sets the single
// column on that line instead.
int drawVerticalText(const GfxRenderer& renderer, const int fontId, const int rightX, int top, const int bottom,
                     const int cell, const int maxChars, const int maxColumns, const std::string& text,
                     const EpdFontFamily::Style style) {
  uint32_t cps[24];
  int count = 0;
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  bool cut = false;
  while (uint32_t cp = utf8NextCodepoint(&p)) {
    if (count == maxChars * maxColumns) {
      cut = true;
      break;
    }
    cps[count++] = cp;
  }
  if (cut) cps[count - 1] = 0x2026;
  if (bottom > 0) top = bottom - std::min(count, maxChars) * cell;
  for (int i = 0; i < count; ++i) {
    const int column = i / maxChars;
    const int row = i % maxChars;
    const int cellLeft = rightX - cell - column * (cell + 2);
    drawVerticalChar(renderer, fontId, cellLeft, top + row * cell, cell, cps[i], style);
  }
  return std::max(1, (count + maxChars - 1) / maxChars);
}

// Seigaiha waves: rows of three nested rings every 7 px, each ring painted over the ones before it.
// A pixel belongs to the last ring set that covers it, so it is found by walking the rows from the bottom up.
void drawWaveBand(const GfxRenderer& renderer, const int ox, const int oy) {
  struct Ring {
    float inner2, outer2;
  };
  static constexpr Ring kRings[3] = {
      {13.4f * 13.4f, 14.6f * 14.6f}, {8.7f * 8.7f, 9.9f * 9.9f}, {4.1f * 4.1f, 5.3f * 5.3f}};
  for (int py = 0; py < kInnerH; ++py) {
    for (int px = 0; px < kBandW; ++px) {
      bool ink = false;
      for (int k = std::min(kBandRows - 1, (py + 13) / 7); k >= 0 && k >= (py - 17) / 7 - 1; --k) {
        const int cy = 2 + 7 * k;
        const float dy = py + 0.5f - cy;
        bool covered = false;
        for (int c = 2; c >= 0 && !covered; --c) {
          const int cx = (k % 2 == 0 ? 0 : -14) + 28 * c;
          const float dx = px + 0.5f - cx;
          const float d2 = dx * dx + dy * dy;
          if (d2 > kRings[0].outer2) continue;
          covered = true;
          for (const Ring& ring : kRings) {
            if (d2 >= ring.inner2 && d2 <= ring.outer2) ink = true;
          }
        }
        if (covered) break;
      }
      if (ink) renderer.drawPixel(ox + px, oy + py, true);
    }
  }
}

void drawPlain(const GfxRenderer& renderer, const int ox, const int oy) {
  renderer.drawRoundedRect(ox + 8, oy + 8, kInnerW - 16, kInnerH - 16, 1, 4, true);
  drawLucideIcon(renderer, icon_ik_cover_drop_56, ox + 46, oy + 76);
  const char* word = tr(STR_THEME_INKTEA);
  renderer.drawText(SMALL_FONT_ID, ox + (kInnerW - renderer.getTextWidth(SMALL_FONT_ID, word, EpdFontFamily::BOLD)) / 2,
                    oy + 140, word, true, EpdFontFamily::BOLD);
}

void drawTitleAuthor(const GfxRenderer& renderer, const int ox, const int oy, const bool pattern, const char* title,
                     const char* author) {
  const std::string titleText = title != nullptr ? title : "";
  const std::string authorText = author != nullptr ? author : "";
  const int titleFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int authorFont = renderer.filenameFontId(SMALL_FONT_ID);
  const int left = pattern ? kBandW + 12 : 14;
  if (pattern) {
    drawWaveBand(renderer, ox, oy);
    renderer.fillRect(ox + kBandW, oy, 1, kInnerH, true);
  }
  if (isJapanese(titleText)) {
    const int titleRight = kInnerW - (pattern ? 22 : 24);
    const int usedColumns =
        drawVerticalText(renderer, renderer.filenameFontId(UI_12_FONT_ID), ox + titleRight, oy + 20, 0, kTitleCell,
                         kColumnChars, pattern ? 1 : 2, titleText, EpdFontFamily::BOLD);
    const int authorRight = titleRight - (pattern ? 40 : 44) - (usedColumns - 1) * (kTitleCell + 2);
    // The author reads from the bottom edge up to the title's end, never into the title columns.
    drawVerticalText(renderer, authorFont, ox + authorRight, 0, oy + kInnerH - 20, kAuthorCell, 9, 1, authorText,
                     EpdFontFamily::REGULAR);
    return;
  }
  const int textW = kInnerW - left - (pattern ? 8 : 14);
  const auto lines = renderer.wrappedText(titleFont, titleText.c_str(), textW, 5, EpdFontFamily::BOLD);
  const int lineH = renderer.getLineHeight(titleFont);
  int y = oy + 18;
  for (const auto& line : lines) {
    renderer.drawText(titleFont, ox + left, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += lineH;
  }
  if (!pattern) renderer.fillRect(ox + left, y + 13, 28, 2, true);
  if (!authorText.empty()) {
    const auto shown = renderer.truncatedText(authorFont, authorText.c_str(), textW);
    renderer.drawText(authorFont, ox + left, oy + kInnerH - 16 - renderer.getLineHeight(authorFont), shown.c_str(),
                      true);
  }
}

// One large first character in a 2 px frame. Returns false when the glyph cannot be measured.
bool drawInitial(const GfxRenderer& renderer, const int ox, const int oy, const char* title) {
  const uint32_t cp = title != nullptr ? firstGlyph(title) : 0;
  if (cp == 0) return false;
  const bool latin = cp < 0x250;
  const int font = renderer.filenameFontId(UI_12_FONT_ID);
  // Latin letters sit as in the board (cap height 84 px); a kanji fills a 95 x 91 px square a little lower.
  const bool drawn =
      latin ? renderer.drawGlyphSmoothCentered(font, cp, EpdFontFamily::BOLD, ox + 73, oy + 105, 100, 84, 0.8f)
            : renderer.drawGlyphSmoothCentered(font, cp, EpdFontFamily::BOLD, ox + 73, oy + 114, 95, 91, 0.5f);
  if (!drawn) return false;
  renderer.drawRoundedRect(ox + 10, oy + 10, kInnerW - 20, kInnerH - 20, 2, 12, true);
  renderer.fillRect(ox + 60, oy + 188, 28, 2, true);
  return true;
}

// Closed book as line art. Strokes are 2 px (the boards' 1.8 / 2.2).
void drawSpine(const GfxRenderer& renderer, const int ox, const int oy) {
  renderer.drawRect(ox + 29, oy + 45, 88, 134, 2, true);                                       // cover
  renderer.fillRect(ox + 45, oy + 45, 2, 134, true);                                           // spine edge
  for (const int y : {66, 72, 152, 158}) renderer.fillRect(ox + 30, oy + y - 1, 16, 2, true);  // stripes
  renderer.drawRoundedRect(ox + 57, oy + 65, 46, 30, 2, 5, true);                              // label
  renderer.fillRect(ox + 58, oy + 107, 44, 2, true);
  renderer.fillRect(ox + 58, oy + 115, 30, 2, true);
  renderer.fillRect(ox + 18, oy + 183, 110, 2, true);  // shelf
}

// Blank ruled page with a bookmark ribbon.
void drawPage(const GfxRenderer& renderer, const int ox, const int oy) {
  renderer.drawRoundedRect(ox + 12, oy + 12, kInnerW - 24, kInnerH - 24, 1, 4, true);
  for (int y = 80; y <= 200; y += 20) renderer.fillRect(ox + 24, oy + y - 1, 100, 2, true);
  renderer.fillRect(ox + 101, oy + 12, 18, 41, false);
  renderer.fillRect(ox + 99, oy + 12, 2, 51, true);
  renderer.fillRect(ox + 119, oy + 12, 2, 51, true);
  renderer.drawLine(ox + 100, oy + 62, ox + 110, oy + 53, 2, true);
  renderer.drawLine(ox + 110, oy + 53, ox + 120, oy + 62, 2, true);
}
}  // namespace

void drawInkteaDefaultCover(const GfxRenderer& renderer, const int boxX, const int boxY, const uint8_t style,
                            const char* title, const char* author) {
  const int ox = boxX + 1;
  const int oy = boxY + 1;
  switch (style) {
    case CrossPointSettings::HOME_COVER_TITLE:
      drawTitleAuthor(renderer, ox, oy, false, title, author);
      return;
    case CrossPointSettings::HOME_COVER_PATTERN:
      drawTitleAuthor(renderer, ox, oy, true, title, author);
      return;
    case CrossPointSettings::HOME_COVER_SPINE:
      drawSpine(renderer, ox, oy);
      return;
    case CrossPointSettings::HOME_COVER_PAGE:
      drawPage(renderer, ox, oy);
      return;
    case CrossPointSettings::HOME_COVER_PLAIN:
      drawPlain(renderer, ox, oy);
      return;
    default:  // Initial, and the safe fallback for an unknown value
      if (!drawInitial(renderer, ox, oy, title)) drawPlain(renderer, ox, oy);
      return;
  }
}

uint8_t inkteaHomeCoverKey() {
  if (!UITheme::isInktea() || SETTINGS.homeCoverMode != CrossPointSettings::HOME_COVER_DEFAULT) return 0;
  return static_cast<uint8_t>(1 + SETTINGS.homeCoverStyle);
}
