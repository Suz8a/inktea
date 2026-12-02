#pragma once

#include <EpdFontFamily.h>
#include <GfxRenderer.h>

#include <algorithm>
#include <string>
#include <vector>

#include "TouchActionButtons.h"
#include "UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
#include "fontIds.h"

// inktea: a framed card (2 px frame, radius 18, 16/20 padding, 8 px gaps) filled top to bottom with centred text,
// a progress bar, framed status rows and side-by-side buttons. The caller runs its content twice: once measuring
// (draw false) and once drawing, so the frame fits the content and touch hits come from the same layout.
namespace InkteaCardFlow {

constexpr int kCardWidth = 400;
constexpr int kPadX = 20;
constexpr int kPadY = 16;
constexpr int kGap = 8;
constexpr int kButtonH = 48;
constexpr int kRowH = 44;
constexpr int kBarH = 18;

// A rounded progress bar: 1 px frame, gray dither fill inside only (the board's 18 px bar).
inline void drawBar(const GfxRenderer& renderer, const int x, const int y, const int w, const int percent) {
  renderer.drawRoundedRect(x, y, w, kBarH, 1, kBarH / 2, true);
  const int inner = (w - 6) * std::clamp(percent, 0, 100) / 100;
  if (inner >= 6) renderer.fillRoundedRect(x + 3, y + 3, inner, kBarH - 6, kBarH / 2 - 3, Color::LightGray);
}

inline int signalBars(const int32_t rssi) { return rssi >= -50 ? 4 : rssi >= -60 ? 3 : rssi >= -70 ? 2 : 1; }

// Four rising bars, filled up to the level and outlined above it.
inline void drawSignalBars(const GfxRenderer& renderer, const int x, const int bottom, const int level) {
  for (int i = 0; i < 4; ++i) {
    const int bh = 5 + i * 4;
    const int bx = x + i * 6;
    if (i < level) {
      renderer.fillRect(bx, bottom - bh, 4, bh, true);
    } else {
      renderer.drawRect(bx, bottom - bh, 4, bh, true);
    }
  }
}

// The framed network row (Wi-Fi glyph, name, signal bars) under a header; returns its bottom edge.
inline int drawNetworkRow(const GfxRenderer& renderer, const Rect& area, const int y, const char* ssid,
                          const int32_t rssi) {
  const int rowH = 44;
  renderer.drawRoundedRect(area.x + 16, y, area.width - 32, rowH, 1, 12, true);
  drawLucideIcon(renderer, icon_ik_wi_fi_24, area.x + 28, y + (rowH - 24) / 2);
  const std::string shown = renderer.truncatedText(UI_10_FONT_ID, ssid, area.width - 150);
  renderer.drawText(UI_10_FONT_ID, area.x + 64, y + (rowH - renderer.getLineHeight(UI_10_FONT_ID)) / 2, shown.c_str(),
                    true);
  drawSignalBars(renderer, area.x + area.width - 16 - 13 - 22, y + rowH / 2 + 8, signalBars(rssi));
  return y + rowH;
}

class Flow {
 public:
  Flow(const GfxRenderer& r, const Rect& area, const int width = kCardWidth, const int padX = kPadX)
      : renderer(r), screen(area), w(std::min(width, area.width - 32)), px(padX) {}

  bool draw = false;
  int top = 0;  // card top (set between the passes)
  int h = 0;    // card height (measured)

  void begin() {
    cursor = kPadY;
    first = true;
  }
  void end() { h = cursor + kPadY; }
  int left() const { return screen.x + (screen.width - w) / 2; }
  Rect frame() const { return Rect{left(), top, w, h}; }
  int innerW() const { return w - 2 * px; }

  // Centred, wrapped text. Returns nothing; advances the cursor.
  void text(const int font, const char* s, const EpdFontFamily::Style style = EpdFontFamily::REGULAR,
            const int maxLines = 3) {
    if (s == nullptr || s[0] == '\0') return;
    gap();
    const auto lines = renderer.wrappedText(font, s, innerW(), maxLines, style);
    const int lh = renderer.getLineHeight(font);
    for (const auto& line : lines) {
      if (draw) {
        const int tw = renderer.getTextWidth(font, line.c_str(), style);
        renderer.drawText(font, left() + (w - tw) / 2, top + cursor, line.c_str(), true, style);
      }
      cursor += lh;
    }
  }
  void bar(const int percent) {
    gap();
    if (draw) drawBar(renderer, left() + px, top + cursor, innerW(), percent);
    cursor += kBarH;
  }
  // Framed row: label left, value right (17 px), min height 44.
  void row(const char* label, const char* value, const int rowGap = 6) {
    cursor += first ? 0 : rowGap;
    if (first) gap();
    if (draw) {
      const int rx = left() + px;
      renderer.drawRoundedRect(rx, top + cursor, innerW(), kRowH, 1, 12, true);
      const std::string valueShown =
          value != nullptr ? renderer.truncatedText(SMALL_FONT_ID, value, innerW() / 2 - 13) : std::string();
      const int vw = renderer.getTextWidth(SMALL_FONT_ID, valueShown.c_str());
      const std::string l = renderer.truncatedText(UI_10_FONT_ID, label, std::max(40, innerW() - vw - 40));
      renderer.drawText(UI_10_FONT_ID, rx + 13, top + cursor + (kRowH - renderer.getLineHeight(UI_10_FONT_ID)) / 2,
                        l.c_str(), true);
      if (value != nullptr)
        renderer.drawText(SMALL_FONT_ID, rx + innerW() - 13 - vw,
                          top + cursor + (kRowH - renderer.getLineHeight(SMALL_FONT_ID)) / 2, valueShown.c_str(), true);
    }
    cursor += kRowH;
    first = false;
    rowsOpen = true;
  }
  // Side-by-side buttons, the confirming one (logical 0) on the right; returns nothing, layout() has the hits.
  void buttons(const uint8_t count, const char* const* labels, const int primary, const int selected = -1,
               const bool confirmRight = true) {
    gap();
    cursor += 4;
    btnLayout = TouchActionButtons::horizontal(Rect{left() + 16, top + cursor, w - 32, kButtonH}, count, kButtonH, 8);
    if (count == 2 && confirmRight) std::swap(btnLayout.buttons[0], btnLayout.buttons[1]);
    if (draw) TouchActionButtons::drawFramed(renderer, btnLayout, labels, primary, selected, UI_10_FONT_ID);
    cursor += kButtonH;
  }
  void space(const int px_) { cursor += px_; }
  const TouchActionButtons::Layout& layout() const { return btnLayout; }

  // Run content(flow) twice and draw the frame in between. Returns the button layout.
  template <typename F>
  TouchActionButtons::Layout run(const bool drawIt, const int topRatioNum, const int topRatioDen, F&& content) {
    draw = false;
    begin();
    content(*this);
    end();
    top = screen.y + (screen.height - h) * topRatioNum / topRatioDen;
    // Re-measure with the real top so button rects are placed.
    begin();
    content(*this);
    end();
    if (drawIt) {
      renderer.fillRoundedRect(left(), top, w, h, 18, Color::White);
      renderer.drawRoundedRect(left(), top, w, h, 2, 18, true);
      draw = true;
      begin();
      content(*this);
      end();
    }
    return btnLayout;
  }

 private:
  void gap() {
    if (first) {
      first = false;
      return;
    }
    cursor += kGap;
  }
  const GfxRenderer& renderer;
  Rect screen;
  int w;
  int px;
  int cursor = 0;
  bool first = true;
  bool rowsOpen = false;
  TouchActionButtons::Layout btnLayout;
};

// Nearby Stats Sync: one card with a bold title, up to three detail lines and (optionally) Sync / Cancel side by side.
inline TouchActionButtons::Layout statsCard(const GfxRenderer& renderer, const Rect& body, const char* title,
                                            const char* line1, const char* line2, const char* hint,
                                            const char* syncLabel, const char* cancelLabel) {
  Flow flow(renderer, body);
  const char* labels[] = {syncLabel, cancelLabel};
  return flow.run(true, 2, 5, [&](Flow& f) {
    f.text(UI_12_FONT_ID, title, EpdFontFamily::BOLD, 2);
    f.text(SMALL_FONT_ID, line1);
    f.text(SMALL_FONT_ID, line2);
    f.text(SMALL_FONT_ID, hint);
    if (syncLabel != nullptr) f.buttons(2, labels, 0, -1, false);
  });
}

}  // namespace InkteaCardFlow
