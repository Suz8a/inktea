// inktea sleep wallpapers (boards RsSlLogo, RsSlCoverFit/Crop, RsSlDash, RsSlStats): light only, no status line,
// rounded 1 px cards, gray dither only inside bars. SleepActivity calls InkteaTheme::drawSleepWallpaper at the top
// of its logo, cover, stats and dashboard renderers and does the refresh itself.
#include <Bitmap.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <string>

#include "InkteaTheme.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/InkteaCardFlow.h"
#include "components/UITheme.h"
#include "components/icons/inkteaIcons.h"
#include "components/themes/SleepWallpaperContext.h"
#include "components/themes/dashboard/DashboardTheme.h"
#include "fontIds.h"
#include "images/InkteaLogo.h"

namespace {
constexpr int kMargin = 16;
constexpr int kGap = 8;
constexpr int kRadius = 16;
constexpr int kTileH = 64;
constexpr int kCoverFrame = 2;

struct Metrics {
  int sm, nm, lg;
  explicit Metrics(const GfxRenderer& r)
      : sm(r.getLineHeight(SMALL_FONT_ID)), nm(r.getLineHeight(UI_10_FONT_ID)), lg(r.getLineHeight(UI_12_FONT_ID)) {}
};

EpdFontFamily::Style styleOf(const bool bold) { return bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR; }

void text(const GfxRenderer& r, const int font, const int x, const int y, const std::string& v, const int maxW,
          const bool bold = false) {
  const std::string shown = r.truncatedText(font, v.c_str(), std::max(1, maxW), styleOf(bold));
  r.drawText(font, x, y, shown.c_str(), true, styleOf(bold));
}

void centred(const GfxRenderer& r, const int font, const int x, const int w, const int y, const std::string& v,
             const bool bold = false) {
  const int tw = std::min(w, r.getTextWidth(font, v.c_str(), styleOf(bold)));
  text(r, font, x + (w - tw) / 2, y, v, w, bold);
}

void rightText(const GfxRenderer& r, const int font, const int right, const int y, const std::string& v,
               const bool bold = false) {
  const int tw = r.getTextWidth(font, v.c_str(), styleOf(bold));
  text(r, font, right - tw, y, v, tw + 2, bold);
}

bool isAscii(const std::string& v) {
  return std::all_of(v.begin(), v.end(), [](const char ch) { return static_cast<unsigned char>(ch) < 0x80; });
}

std::string duration(const uint32_t seconds) {
  char b[24];
  formatCompactReadingDuration(seconds, b, sizeof(b));
  return b;
}

std::string minutesText(const uint32_t seconds) { return seconds == 0 ? "0m" : duration(seconds); }

std::string daysText(const uint32_t n) {
  char b[24];
  snprintf(b, sizeof(b), "%lu %s", static_cast<unsigned long>(n), n == 1 ? tr(STR_STATS_DAY) : tr(STR_STATS_DAYS));
  return b;
}

std::string timeLeftText(const uint32_t seconds) {
  char b[40];
  inkteaFormatTimeLeft(seconds, b, sizeof(b));
  return b;
}

// Stacked figures (value over label), each in its own rounded rectangle; width = full row split into `count`.
void tiles(const GfxRenderer& r, const Metrics& m, const int x, const int totalW, const int y, const int h,
           const int count, const std::string* values, const std::string* labels) {
  const int w = (totalW - (count - 1) * kGap) / count;
  for (int i = 0; i < count; ++i) {
    const int tx = x + i * (w + kGap);
    r.drawRoundedRect(tx, y, w, h, 1, kRadius, true);
    const int ty = y + (h - m.lg - m.sm) / 2;
    centred(r, UI_12_FONT_ID, tx + 4, w - 8, ty, values[i], true);
    centred(r, SMALL_FONT_ID, tx + 4, w - 8, ty + m.lg, labels[i]);
  }
}

// A thin rounded progress bar: 1 px frame, gray dither inside only.
void meter(const GfxRenderer& r, const int x, const int y, const int w, const int h, const float percent) {
  const int inner = static_cast<int>(std::clamp(percent, 0.0f, 100.0f) * static_cast<float>(w - 4) / 100.0f);
  if (inner >= h - 2) r.fillRoundedRect(x + 2, y + 2, inner, h - 4, (h - 4) / 2, Color::LightGray);
  r.drawRoundedRect(x, y, w, h, 1, h / 2, true);
}

// ---- figures shared by the dashboard and stats wallpapers (same arithmetic as the inktea Reading Stats) ----

struct Figures {
  bool clock = false;
  bool finished = false;
  float percent = 0.0f;
  uint32_t seconds = 0;
  uint32_t left = 0;  // 0 = unknown / finished
  std::string started, reading, finish, finishLabel;
  uint32_t dailyAverage = 0;
  bool hasDaily = false;
};

Figures figuresFor(const BookReadingStats& stats, const float progressPercent) {
  Figures f;
  f.clock = halClock.isAvailable();
  f.percent = std::max(0.0f, progressPercent);
  f.finished = stats.isCompleted || progressPercent >= 99.0f;
  f.seconds = stats.totalReadingSeconds;
  if (!f.finished) {
    if (stats.estimatedTimeLeftSeconds > 0) {
      f.left = stats.estimatedTimeLeftSeconds;
    } else if (progressPercent > 0.0f && stats.totalReadingSeconds >= 120) {
      f.left = static_cast<uint32_t>(
          static_cast<float>(stats.totalReadingSeconds) * (100.0f - progressPercent) / progressPercent + 0.5f);
    }
  }
  f.started = "-";
  f.reading = "-";
  f.finish = "-";
  f.finishLabel = I18N.get(f.finished ? StrId::STR_STATS_FINISHED_DATE : StrId::STR_STATS_EST_FINISH_DATE);
  if (!f.clock) return f;

  ReadingStatsDateTime now;
  const bool hasNow = getCurrentLocalReadingStatsDateTime(now) && now.isValid();
  const ReadingStatsDate& start = stats.startDate;
  char date[24] = "-";
  formatReadingStatsShortDate(start, date, sizeof(date));
  f.started = date;
  if (start.isValid()) {
    const ReadingStatsDate end =
        f.finished && stats.finishedDate.isValid() ? stats.finishedDate : (hasNow ? now.date : ReadingStatsDate{});
    if (end.isValid()) {
      const uint16_t days = readingSpanDaysElapsed(start, end);
      f.reading = daysText(days);
      f.dailyAverage = stats.totalReadingSeconds / std::max<uint16_t>(1, days);
      f.hasDaily = true;
    }
  }
  char finish[24] = "-";
  if (f.finished) {
    formatReadingStatsShortDate(stats.finishedDate, finish, sizeof(finish));
  } else if (f.left > 0 && f.seconds > 0 && start.isValid() && hasNow) {
    const uint32_t first = readingStatsDayIndex(start);
    const uint32_t today = readingStatsDayIndex(now.date);
    if (today >= first) {
      const uint64_t days = (static_cast<uint64_t>(f.left) * (today - first + 1) + f.seconds - 1) / f.seconds;
      ReadingStatsDate end;
      if (days < 3650 && readingStatsDateFromDayIndex(today + static_cast<uint32_t>(days), end)) {
        formatReadingStatsShortDate(end, finish, sizeof(finish));
      }
    }
  }
  f.finish = finish;
  return f;
}

std::string pagesPerMinute(const BookReadingStats& stats) {
  char b[12];
  const float v = stats.totalReadingSeconds > 60 ? static_cast<float>(stats.totalPagesTurned) * 60.0f /
                                                       static_cast<float>(stats.totalReadingSeconds)
                                                 : 0.0f;
  snprintf(b, sizeof(b), "%.1f", v);
  return b;
}

std::string statusText(const Figures& f, const float progressPercent) {
  if (f.finished) return tr(STR_INSIGHTS_FINISHED);
  if (f.left > 0) return timeLeftText(f.left);
  (void)progressPercent;
  return "";
}

// ---- logo ----

// Letter-spaced capitals inside a rounded 2 px pill (the board's SLEEPING chip), centred on the page.
void drawPill(const GfxRenderer& r, const int pageWidth, const int top, const std::string& label) {
  constexpr int spacing = 2;
  constexpr int padX = 24;
  constexpr int padY = 6;
  constexpr int border = 2;
  const int font = UI_10_FONT_ID;
  std::string chars[24];
  int count = 0;
  int textW = 0;
  for (size_t i = 0; i < label.size() && count < 24;) {
    size_t n = 1;
    while (i + n < label.size() && (static_cast<unsigned char>(label[i + n]) & 0xC0) == 0x80) ++n;
    chars[count] = label.substr(i, n);
    textW += r.getTextWidth(font, chars[count].c_str()) + spacing;
    ++count;
    i += n;
  }
  textW = std::max(0, textW - spacing);
  const int lineH = r.getLineHeight(font);
  const int w = textW + 2 * padX + 2 * border;
  const int h = lineH + 2 * padY + 2 * border;
  const int x = (pageWidth - w) / 2;
  r.drawRoundedRect(x, top, w, h, border, std::min(18, h / 2), true);
  int cx = x + border + padX;
  for (int i = 0; i < count; ++i) {
    r.drawText(font, cx, top + border + padY, chars[i].c_str(), true);
    cx += r.getTextWidth(font, chars[i].c_str()) + spacing;
  }
}

void drawLogo(const GfxRenderer& r) {
  const int pageWidth = r.getScreenWidth();
  const int pageHeight = r.getScreenHeight();
  r.clearScreen();
  r.drawIcon(InkteaLogo::Emblem, (pageWidth - InkteaLogo::EmblemWidth) / 2,
             pageHeight / 2 + InkteaLogo::EmblemFromCentreY, InkteaLogo::EmblemWidth, InkteaLogo::EmblemHeight);
  r.drawIcon(InkteaLogo::Wordmark, (pageWidth - InkteaLogo::WordmarkWidth) / 2,
             pageHeight / 2 + InkteaLogo::WordmarkFromCentreY, InkteaLogo::WordmarkWidth, InkteaLogo::WordmarkHeight);
  drawPill(r, pageWidth, pageHeight / 2 + 220, tr(STR_SLEEPING));
}

// ---- cover frame ----

void drawCoverFrame(const GfxRenderer& r, const Rect& rect) {
  if (rect.width <= 0 || rect.height <= 0) return;
  r.drawRect(rect.x, rect.y, rect.width, rect.height, kCoverFrame, true);
}

// ---- dashboard ----

std::string coverPathFor(const RecentBook& book, const Rect& sleepRect) {
  if (book.coverBmpPath.empty()) return {};
  if (FsHelpers::hasEpubExtension(book.path)) {
    const std::string adaptive =
        Epub(book.path, "/.crosspoint").getAdaptiveThumbBmpPath(sleepRect.width, sleepRect.height);
    if (Storage.exists(adaptive.c_str())) return adaptive;
  }
  return UITheme::getCoverThumbPath(book.coverBmpPath, sleepRect.width, sleepRect.height, false);
}

// The cover inside its rounded 1 px box; a book glyph when there is no artwork.
void drawCoverBox(const GfxRenderer& r, const Rect& box, const RecentBook& book) {
  bool drawn = false;
  const std::string path = coverPathFor(book, DashboardTheme::getSleepCoverRect(r));
  if (!path.empty() && Storage.exists(path.c_str())) {
    HalFile file;
    if (Storage.openFileForRead("SLP", path, file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
        const float scale = std::min(1.0f, std::min(static_cast<float>(box.width) / bitmap.getWidth(),
                                                    static_cast<float>(box.height) / bitmap.getHeight()));
        const int w = std::min(box.width, std::max(1, static_cast<int>(std::ceil(bitmap.getWidth() * scale))));
        const int h = std::min(box.height, std::max(1, static_cast<int>(std::ceil(bitmap.getHeight() * scale))));
        r.drawBitmap(bitmap, box.x + (box.width - w) / 2, box.y + (box.height - h) / 2, w, h);
        drawn = true;
      }
      file.close();
    }
  }
  if (!drawn) {
    drawLucideIcon(r, icon_ik_book_56, box.x + (box.width - icon_ik_book_56.w) / 2,
                   box.y + (box.height - icon_ik_book_56.h) / 2);
  }
  r.maskRoundedRectOutsideCorners(box.x, box.y, box.width, box.height, 8);
  r.drawRoundedRect(box.x, box.y, box.width, box.height, 1, 8, true);
}

const char* readerTypeLabel(const GlobalReadingStats* global) {
  if (global == nullptr) return tr(STR_STATS_NEW_READER);
  const auto& values = global->timeOfDaySeconds;
  if (std::accumulate(values.begin(), values.end(), 0u) == 0) return tr(STR_STATS_NEW_READER);
  switch (std::distance(values.begin(), std::max_element(values.begin(), values.end()))) {
    case 0:
      return tr(STR_STATS_MORNING_READER);
    case 1:
      return tr(STR_STATS_AFTERNOON_READER);
    case 2:
      return tr(STR_STATS_EVENING_READER);
    default:
      return tr(STR_STATS_NIGHT_READER);
  }
}

// "<b>14</b> day streak" at the left, the reader type at the right.
void drawStreakLine(const GfxRenderer& r, const Metrics& m, const int y, const int left, const int right,
                    const GlobalReadingStats* global, const bool clock) {
  const int font = UI_10_FONT_ID;
  if (!clock) {
    // No clock: the totals the legacy dashboard shows instead of the streak.
    char total[40];
    BookReadingStats::formatDuration(global != nullptr ? global->totalReadingSeconds : 0, total, sizeof(total));
    const std::string books = std::to_string(global != nullptr ? global->completedBooks : 0);
    const std::string a = std::string(total) + " " + tr(STR_STATS_TOTAL_READING_TIME_LBL_SHORT);
    const std::string b = books + " " + tr(STR_STATS_COMPLETED_LBL);
    text(r, font, left, y, a, (right - left) / 2 - 8);
    rightText(r, font, right, y, b);
    return;
  }
  ReadingStatsDateTime now;
  const unsigned streak = global != nullptr && getCurrentLocalReadingStatsDateTime(now) && now.isValid()
                              ? global->currentReadingStreak(&now.date)
                              : 0;
  if (streak == 0) {
    text(r, font, left, y, tr(STR_STATS_NO_STREAK), (right - left) / 2 - 8);
  } else {
    char number[12];
    snprintf(number, sizeof(number), "%u", streak);
    const char* rest = strstr(tr(STR_STATS_DAY_STREAK_FORMAT), "%u");  // "%u day streak"
    rest = rest != nullptr ? rest + 2 : " day streak";
    r.drawText(font, left, y, number, true, EpdFontFamily::BOLD);
    r.drawText(font, left + r.getTextWidth(font, number, EpdFontFamily::BOLD), y, rest, true);
  }
  rightText(r, font, right, y, readerTypeLabel(global));
  (void)m;
}

void drawDashboard(const GfxRenderer& r, const SleepWallpaperContext& ctx) {
  const Metrics m(r);
  const int pageWidth = r.getScreenWidth();
  r.clearScreen();
  const RecentBook empty;
  const RecentBook& book = ctx.book != nullptr ? *ctx.book : empty;
  const int cardX = kMargin;
  const int cardW = pageWidth - 2 * kMargin;
  constexpr int cardY = 40;
  constexpr int cardH = 360;
  r.drawRoundedRect(cardX, cardY, cardW, cardH, 1, kRadius, true);
  drawCoverBox(r, Rect{cardX + 14, cardY + 14, 176, cardH - 28}, book);

  const int textX = cardX + 14 + 176 + 20;
  const int textW = cardX + cardW - 14 - textX;
  const int titleFont = r.filenameFontId(UI_12_FONT_ID);
  const int subFont = r.filenameFontId(UI_10_FONT_ID);
  const int limit = cardY + 282;  // the progress block starts below this line
  int y = cardY + 18;
  const char* title = book.title.empty() ? book.path.c_str() : book.title.c_str();
  for (const auto& line : r.wrappedText(titleFont, title, textW, 3, EpdFontFamily::BOLD)) {
    if (y + m.lg > limit) break;
    r.drawText(titleFont, textX, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += m.lg;
  }
  const char* subtitle =
      ctx.chapterTitle != nullptr && ctx.chapterTitle[0] != '\0' ? ctx.chapterTitle : book.author.c_str();
  if (subtitle != nullptr && subtitle[0] != '\0') {
    y += 8;
    const int subH = r.getLineHeight(subFont);
    for (const auto& line : r.wrappedText(subFont, subtitle, textW, 2)) {
      if (y + subH > limit) break;
      r.drawText(subFont, textX, y, line.c_str(), true);
      y += subH;
    }
  }

  const BookReadingStats none;
  const BookReadingStats& stats = ctx.stats != nullptr ? *ctx.stats : none;
  const Figures f = figuresFor(stats, ctx.progressPercent);
  if (ctx.progressPercent >= 0.0f) {
    const int labelY = cardY + 282;
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(ctx.progressPercent + 0.5f));
    r.drawText(UI_10_FONT_ID, textX, labelY, pct, true, EpdFontFamily::BOLD);
    const std::string status = statusText(f, ctx.progressPercent);
    if (!status.empty()) {
      const int pctW = r.getTextWidth(UI_10_FONT_ID, pct, EpdFontFamily::BOLD);
      const std::string shown = r.truncatedText(UI_10_FONT_ID, status.c_str(), std::max(1, textW - pctW - 12));
      rightText(r, UI_10_FONT_ID, textX + textW, labelY, shown);
    }
    InkteaCardFlow::drawBar(r, textX, labelY + m.nm + 8, textW, f.finished ? 100 : static_cast<int>(f.percent + 0.5f));
  }

  const int tilesX = kMargin;
  const int tilesW = pageWidth - 2 * kMargin;
  int ty = cardY + cardH + 16;
  const bool showStats = ctx.stats != nullptr;
  if (showStats) {
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(f.percent + 0.5f));
    const std::string left = f.left > 0 ? timeLeftText(f.left) : "-";
    if (f.clock) {
      const std::string a[3] = {duration(f.seconds), left, ctx.progressPercent >= 0.0f ? pct : "-"};
      const std::string la[3] = {tr(STR_STATS_TIME_LBL), tr(STR_TIME_LEFT_SHORT), tr(STR_STATS_PROGRESS_LBL)};
      tiles(r, m, tilesX, tilesW, ty, kTileH, 3, a, la);
      ty += kTileH + kGap;
      const std::string b[3] = {f.hasDaily ? duration(f.dailyAverage) : "-", pagesPerMinute(stats), f.reading};
      const std::string lb[3] = {tr(STR_STATS_DAILY_AVG_LBL), tr(STR_STATS_PAGES_PER_MIN),
                                 std::string(tr(STR_STATS_STARTED)) + " " + f.started};
      tiles(r, m, tilesX, tilesW, ty, kTileH, 3, b, lb);
      ty += kTileH + kGap;
      const std::string c[1] = {f.finish};
      const std::string lc[1] = {f.finishLabel};
      tiles(r, m, tilesX, tilesW, ty, kTileH, 1, c, lc);
      ty += kTileH;
    } else {
      const std::string a[3] = {duration(f.seconds), left, ctx.progressPercent >= 0.0f ? pct : "-"};
      const std::string la[3] = {tr(STR_STATS_TIME_LBL), tr(STR_TIME_LEFT_SHORT), tr(STR_STATS_PROGRESS_LBL)};
      tiles(r, m, tilesX, tilesW, ty, kTileH, 3, a, la);
      ty += kTileH + kGap;
      const uint32_t sessions = stats.sessionCount;
      const std::string b[3] = {pagesPerMinute(stats), std::to_string(sessions),
                                sessions ? duration(stats.totalReadingSeconds / sessions) : "-"};
      const std::string lb[3] = {tr(STR_STATS_PAGES_PER_MIN), tr(STR_STATS_SESSIONS_LBL), tr(STR_INSIGHTS_PER_SESSION)};
      tiles(r, m, tilesX, tilesW, ty, kTileH, 3, b, lb);
      ty += kTileH;
    }
  }
  if (SETTINGS.shouldTrackReadingStats()) {
    drawStreakLine(r, m, std::max(ty + 40, cardY + cardH + 264), kMargin, pageWidth - kMargin, ctx.global, f.clock);
  }
}

// ---- stats wallpaper ----

// A card with a bold title; returns where the rows start.
int titledCard(const GfxRenderer& r, const Metrics& m, const int y, const int h, const std::string& title) {
  r.drawRoundedRect(kMargin, y, r.getScreenWidth() - 2 * kMargin, h, 1, kRadius, true);
  text(r, UI_10_FONT_ID, kMargin + 12, y + 8, title, r.getScreenWidth() - 2 * kMargin - 24, true);
  return y + 8 + m.nm + 6;
}

// Label, a thin dithered bar and the value on one line per row.
void rowBars(const GfxRenderer& r, const Metrics& m, int y, const int rowH, const int count, const std::string* labels,
             const uint32_t* values, const std::string* valueText) {
  const int left = kMargin + 12;
  const int right = r.getScreenWidth() - kMargin - 12;
  // Both cards share one bar column (label column 96 px, bars up to 200 px less than the card width).
  uint32_t top = 1;
  for (int i = 0; i < count; ++i) top = std::max(top, values[i]);
  const int labelW = 96;
  const int barX = left + labelW;
  const int barMax = std::max(10, r.getScreenWidth() - 2 * kMargin - 200);
  for (int i = 0; i < count; ++i) {
    const int ty = y + (rowH - m.sm) / 2;
    text(r, SMALL_FONT_ID, left, ty, labels[i], labelW + 2);
    rightText(r, SMALL_FONT_ID, right, ty, valueText[i]);
    const int fill = values[i] ? std::max(8, static_cast<int>(static_cast<uint64_t>(barMax) * values[i] / top)) : 0;
    if (fill > 0) {
      const int by = y + (rowH - 10) / 2;
      r.fillRoundedRect(barX + 1, by + 1, fill - 2, 8, 4, Color::LightGray);
      r.drawRoundedRect(barX, by, fill, 10, 1, 5, true);
    }
    y += rowH;
  }
}

void drawStats(const GfxRenderer& r, const SleepWallpaperContext& ctx) {
  const Metrics m(r);
  const int pageWidth = r.getScreenWidth();
  const int innerW = pageWidth - 2 * kMargin;
  r.clearScreen();
  text(r, UI_12_FONT_ID, kMargin, 24, tr(STR_READING_STATS), innerW, true);
  const std::string title = ctx.title != nullptr ? *ctx.title : "";
  int y = 24 + m.lg + 16;
  if (!title.empty()) {
    const int titleFont = r.filenameFontId(UI_12_FONT_ID);
    text(r, titleFont, kMargin, y, title, innerW, isAscii(title));
    y += r.getLineHeight(titleFont) + 8;
  }

  const BookReadingStats none;
  const BookReadingStats& stats = ctx.stats != nullptr ? *ctx.stats : none;
  const Figures f = figuresFor(stats, ctx.progressPercent);

  // Progress card: label and percentage over a 12 px bar.
  constexpr int progressH = 64;
  r.drawRoundedRect(kMargin, y, innerW, progressH, 1, kRadius, true);
  text(r, UI_10_FONT_ID, kMargin + 12, y + 8, tr(STR_STATS_PROGRESS_LBL), innerW / 2, true);
  char pct[8];
  snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(f.percent + 0.5f));
  rightText(r, UI_12_FONT_ID, kMargin + innerW - 12, y + 5, pct, true);
  meter(r, kMargin + 12, y + progressH - 12 - 12, innerW - 24, 12, f.finished ? 100.0f : f.percent);
  y += progressH + kGap;

  const uint32_t sessions = stats.sessionCount;
  const std::string timeRead = duration(f.seconds);
  const std::string perSession = sessions ? duration(stats.totalReadingSeconds / sessions) : "-";
  const std::string ppm = pagesPerMinute(stats);
  const std::string left = f.left > 0 ? timeLeftText(f.left) : "-";
  if (f.clock) {
    const std::string a[3] = {timeRead, std::to_string(sessions), perSession};
    const std::string la[3] = {tr(STR_INSIGHTS_TIME_READ), tr(STR_STATS_SESSIONS_LBL), tr(STR_INSIGHTS_PER_SESSION)};
    tiles(r, m, kMargin, innerW, y, kTileH, 3, a, la);
    y += kTileH + kGap;
    const std::string b[3] = {f.started, f.reading, f.finish};
    const std::string lb[3] = {tr(STR_STATS_STARTED), tr(STR_INKTEA_READING_FOR), f.finishLabel};
    tiles(r, m, kMargin, innerW, y, kTileH, 3, b, lb);
    y += kTileH + kGap;
    const std::string c[2] = {left, ppm};
    const std::string lc[2] = {tr(STR_TIME_LEFT_SHORT), tr(STR_STATS_PAGES_PER_MIN)};
    tiles(r, m, kMargin, innerW, y, kTileH, 2, c, lc);
    y += kTileH + 16;

    // Time of Day.
    constexpr int todRow = 22;
    int h = 8 + m.nm + 6 + 4 * todRow + 8;
    int inner = titledCard(r, m, y, h, tr(STR_STATS_TIME_OF_DAY));
    uint32_t total = 0;
    for (const uint32_t v : stats.timeOfDaySeconds) total += v;
    if (total == 0) {
      centred(r, SMALL_FONT_ID, kMargin, innerW, inner + (4 * todRow - m.sm) / 2, tr(STR_INSIGHTS_NO_DATA));
    } else {
      const std::string labels[4] = {tr(STR_STATS_MORNING), tr(STR_STATS_AFTERNOON), tr(STR_STATS_EVENING),
                                     tr(STR_STATS_NIGHT)};
      std::string texts[4];
      for (int i = 0; i < 4; ++i) texts[i] = minutesText(stats.timeOfDaySeconds[i]);
      rowBars(r, m, inner, todRow, 4, labels, stats.timeOfDaySeconds.data(), texts);
    }
    y += h + 12;

    // Day of Week.
    h = 8 + m.nm + 6 + 7 * todRow + 8;
    if (y + h > r.getScreenHeight() - 8) return;  // a short screen keeps the first card only
    inner = titledCard(r, m, y, h, tr(STR_STATS_DAY_OF_WEEK));
    const std::string labels[7] = {tr(STR_STATS_MON), tr(STR_STATS_TUE), tr(STR_STATS_WED), tr(STR_STATS_THU),
                                   tr(STR_STATS_FRI), tr(STR_STATS_SAT), tr(STR_STATS_SUN)};
    std::string texts[7];
    for (int i = 0; i < 7; ++i) texts[i] = minutesText(stats.dayOfWeekSeconds[i]);
    rowBars(r, m, inner, todRow, 7, labels, stats.dayOfWeekSeconds.data(), texts);
  } else {
    // No clock: no dates or time-of-day data, so two rows of two tiles.
    const std::string a[2] = {timeRead, std::to_string(sessions)};
    const std::string la[2] = {tr(STR_INSIGHTS_TIME_READ), tr(STR_STATS_SESSIONS_LBL)};
    tiles(r, m, kMargin, innerW, y, kTileH, 2, a, la);
    y += kTileH + kGap;
    const std::string b[2] = {perSession, ppm};
    const std::string lb[2] = {tr(STR_INSIGHTS_PER_SESSION), tr(STR_STATS_PAGES_PER_MIN)};
    tiles(r, m, kMargin, innerW, y, kTileH, 2, b, lb);
    y += kTileH + kGap;
    const std::string c[1] = {left};
    const std::string lc[1] = {tr(STR_TIME_LEFT_SHORT)};
    tiles(r, m, kMargin, innerW, y, kTileH, 1, c, lc);
  }
}
}  // namespace

bool InkteaTheme::drawSleepWallpaper(const GfxRenderer& renderer, const SleepWallpaperKind kind,
                                     const SleepWallpaperContext& ctx) const {
  switch (kind) {
    case SleepWallpaperKind::Default:
      drawLogo(renderer);
      return true;
    case SleepWallpaperKind::Cover:
      drawCoverFrame(renderer, ctx.cover);
      return true;
    case SleepWallpaperKind::Dashboard:
      drawDashboard(renderer, ctx);
      return true;
    case SleepWallpaperKind::Stats:
      drawStats(renderer, ctx);
      return true;
  }
  return false;
}
