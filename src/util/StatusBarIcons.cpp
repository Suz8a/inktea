#include "StatusBarIcons.h"

#include <GfxRenderer.h>

#include <algorithm>
#include <cstring>

namespace StatusBarIcons {
namespace {
const char* const kNames[Count] = {"i_book",      "i_bookmark", "i_clock",    "i_battery",
                                   "i_hourglass", "i_page",     "i_calendar", "i_chart"};
const StrId kLabels[Count] = {StrId::STR_SB_ICON_BOOK,     StrId::STR_SB_ICON_BOOKMARK,  StrId::STR_SB_ICON_CLOCK,
                              StrId::STR_SB_ICON_BATTERY,  StrId::STR_SB_ICON_HOURGLASS, StrId::STR_SB_ICON_PAGE,
                              StrId::STR_SB_ICON_CALENDAR, StrId::STR_SB_ICON_CHART};
constexpr int kGap = 3;
}  // namespace

const char* tokenName(const int id) { return id >= 0 && id < Count ? kNames[id] : ""; }
StrId label(const int id) { return kLabels[id >= 0 && id < Count ? id : 0]; }

int idForToken(const char* name, const size_t len) {
  for (int i = 0; i < Count; ++i) {
    if (strlen(kNames[i]) == len && strncmp(kNames[i], name, len) == 0) return i;
  }
  return -1;
}

void draw(const GfxRenderer& r, const int id, const int x, const int y, const int size, const bool black) {
  const int s = std::max(8, size);
  const int lw = s >= 24 ? 2 : 1;
  const auto line = [&](const int x1, const int y1, const int x2, const int y2) {
    r.drawLine(x + x1 * (s - 1) / 100, y + y1 * (s - 1) / 100, x + x2 * (s - 1) / 100, y + y2 * (s - 1) / 100, lw,
               black);
  };
  const auto at = [&](const int p) { return p * (s - 1) / 100; };
  switch (id) {
    case Book:  // Open book: two pages meeting at the spine.
      line(50, 22, 50, 88);
      line(50, 22, 8, 12);
      line(8, 12, 8, 78);
      line(8, 78, 50, 88);
      line(50, 22, 92, 12);
      line(92, 12, 92, 78);
      line(92, 78, 50, 88);
      break;
    case Bookmark:
      line(22, 4, 78, 4);
      line(78, 4, 78, 96);
      line(78, 96, 50, 72);
      line(50, 72, 22, 96);
      line(22, 96, 22, 4);
      break;
    case Clock:
      r.drawRoundedRect(x, y, s, s, lw, s / 2, black);
      line(50, 50, 50, 22);
      line(50, 50, 72, 62);
      break;
    case Battery: {
      const int bodyH = at(56);
      const int top = y + (s - bodyH) / 2;
      r.drawRect(x, top, at(88), bodyH, lw, black);
      r.fillRect(x + at(88), top + bodyH / 4, std::max(2, s / 8), std::max(2, bodyH / 2), black);
      r.fillRect(x + lw + 1, top + lw + 1, std::max(1, at(52)), std::max(1, bodyH - 2 * (lw + 1)), black);
      break;
    }
    case Hourglass:
      line(18, 4, 82, 4);
      line(18, 96, 82, 96);
      line(22, 4, 78, 96);
      line(78, 4, 22, 96);
      break;
    case Page:
      line(18, 4, 62, 4);
      line(62, 4, 84, 26);
      line(84, 26, 84, 96);
      line(84, 96, 18, 96);
      line(18, 96, 18, 4);
      line(62, 4, 62, 26);
      line(62, 26, 84, 26);
      line(32, 52, 70, 52);
      line(32, 72, 70, 72);
      break;
    case Calendar:
      r.drawRect(x, y + at(14), s, s - at(14), lw, black);
      line(0, 38, 100, 38);
      line(28, 2, 28, 24);
      line(72, 2, 72, 24);
      break;
    case Chart:
      line(4, 96, 96, 96);
      r.fillRect(x + at(12), y + at(52), std::max(2, s / 5), s - at(52), black);
      r.fillRect(x + at(42), y + at(24), std::max(2, s / 5), s - at(24), black);
      r.fillRect(x + at(72), y + at(4), std::max(2, s / 5), s - at(4), black);
      break;
    default:
      break;
  }
}

int iconSizeFor(const GfxRenderer& renderer, const int fontId) {
  return std::max(10, renderer.getLineHeight(fontId) - 6);
}

namespace {
// Calls onText(begin, len), onIcon(id) and onLight(on) in order.
template <typename TextFn, typename IconFn, typename LightFn>
void walk(const char* text, TextFn onText, IconFn onIcon, LightFn onLight) {
  const char* run = text;
  const char* p = text;
  while (*p) {
    const bool icon = *p == ICON_MARKER && p[1] >= 'A' && p[1] < 'A' + Count;
    const bool light = *p == LIGHT_ON || *p == LIGHT_OFF;
    if (icon || light) {
      if (p > run) onText(run, static_cast<size_t>(p - run));
      if (icon) {
        onIcon(p[1] - 'A');
        p += 2;
      } else {
        onLight(*p == LIGHT_ON);
        ++p;
      }
      run = p;
    } else {
      ++p;
    }
  }
  if (p > run) onText(run, static_cast<size_t>(p - run));
}

// Light text: erase every other pixel of the drawn area, leaving a dotted gray.
void lighten(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const bool black) {
  for (int py = y; py < y + h; ++py) {
    for (int px = x + ((py - y) & 1); px < x + w; px += 2) renderer.drawPixel(px, py, !black);
  }
}
}  // namespace

int measure(const GfxRenderer& renderer, const int fontId, const char* text) {
  int width = 0;
  const int icon = iconSizeFor(renderer, fontId);
  walk(
      text,
      [&](const char* begin, const size_t len) {
        width += renderer.getTextWidth(fontId, std::string(begin, len).c_str());
      },
      [&](const int) { width += icon + kGap; }, [](const bool) {});
  return width;
}

int drawSegments(const GfxRenderer& renderer, const int fontId, const int x, const int y, const char* text,
                 const bool black) {
  int cursor = x;
  bool light = false;
  const int icon = iconSizeFor(renderer, fontId);
  const int lineHeight = renderer.getLineHeight(fontId);
  const int iconY = y + (lineHeight - icon) / 2;
  walk(
      text,
      [&](const char* begin, const size_t len) {
        const std::string part(begin, len);
        renderer.drawText(fontId, cursor, y, part.c_str(), black);
        const int width = renderer.getTextWidth(fontId, part.c_str());
        if (light) lighten(renderer, cursor, y, width, lineHeight, black);
        cursor += width;
      },
      [&](const int id) {
        draw(renderer, id, cursor, iconY, icon, black);
        if (light) lighten(renderer, cursor, iconY, icon, icon, black);
        cursor += icon + kGap;
      },
      [&](const bool on) { light = on; });
  return cursor - x;
}

std::string withoutIcons(const char* text) {
  std::string out;
  walk(text, [&](const char* begin, const size_t len) { out.append(begin, len); }, [](const int) {}, [](const bool) {});
  return out;
}

}  // namespace StatusBarIcons
