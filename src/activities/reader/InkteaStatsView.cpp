#include "InkteaStatsView.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "BookStatsView.h"
#include "MappedInputManager.h"
#include "components/ButtonFocus.h"
#include "components/CompactHeader.h"
#include "components/HeaderDate.h"
#include "components/TouchHeaderBackButton.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/icons/inkteaIcons.h"
#include "components/themes/inktea/InkteaTheme.h"
#include "fontIds.h"

namespace InkteaStatsView {
namespace {
constexpr int kMargin = 16;
constexpr int kPad = 14;
constexpr int kGap = 8;
constexpr int kRadius = 16;
constexpr int kTabH = 44;
constexpr int kDotsClearance = 26;

struct Canvas {
  GfxRenderer& r;
  int x;
  int w;
  int sm;  // line heights of SMALL, UI_10, UI_12
  int nm;
  int lg;
};

std::string clip(const Canvas& c, const int font, const std::string& v, const int maxW, const bool bold) {
  return c.r.truncatedText(font, v.c_str(), std::max(1, maxW), bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
}

int widthOf(const Canvas& c, const int font, const std::string& v, const bool bold = false) {
  return c.r.getTextWidth(font, v.c_str(), bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
}

void text(const Canvas& c, const int font, const int x, const int y, const std::string& v, const int maxW,
          const bool bold = false) {
  const std::string shown = clip(c, font, v, maxW, bold);
  c.r.drawText(font, x, y, shown.c_str(), true, bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
}

void centred(const Canvas& c, const int font, const int x, const int w, const int y, const std::string& v,
             const bool bold = false) {
  const int tw = std::min(w, widthOf(c, font, v, bold));
  text(c, font, x + (w - tw) / 2, y, v, w, bold);
}

void rightText(const Canvas& c, const int font, const int right, const int y, const std::string& v,
               const bool bold = false) {
  const int tw = widthOf(c, font, v, bold);
  text(c, font, right - tw, y, v, tw + 2, bold);
}

void card(const Canvas& c, const int y, const int h) { c.r.drawRoundedRect(c.x, y, c.w, h, 1, kRadius, true); }

// A card with a bold title and an optional small note on the right; returns where its content starts.
int titledCard(const Canvas& c, const int y, const int h, const std::string& title, const std::string& note = "") {
  card(c, y, h);
  const int noteW = note.empty() ? 0 : widthOf(c, SMALL_FONT_ID, note);
  text(c, UI_10_FONT_ID, c.x + kPad, y + 8, title, c.w - 3 * kPad - noteW, true);
  if (noteW) rightText(c, SMALL_FONT_ID, c.x + c.w - kPad, y + 8 + c.nm - c.sm, note);
  return y + 8 + c.nm + 6;
}

void meter(const Canvas& c, const int x, const int y, const int w, const float percent, const int h = 12) {
  const int filled = static_cast<int>(std::clamp(percent, 0.0f, 100.0f) * static_cast<float>(w - 4) / 100.0f);
  if (filled > 0) c.r.fillRectDither(x + 2, y + 2, filled, h - 4, Color::LightGray);
  c.r.drawRoundedRect(x, y, w, h, 1, h / 2, true);
}

// Stacked figures (value over label), each in its own rounded rectangle.
void tiles(const Canvas& c, const int y, const int h, const int count, const std::string* values,
           const std::string* labels) {
  const int w = (c.w - (count - 1) * kGap) / count;
  for (int i = 0; i < count; ++i) {
    const int x = c.x + i * (w + kGap);
    c.r.drawRoundedRect(x, y, w, h, 1, kRadius, true);
    const int ty = y + (h - c.lg - c.sm) / 2;
    centred(c, UI_12_FONT_ID, x + 4, w - 8, ty, values[i], true);
    centred(c, SMALL_FONT_ID, x + 4, w - 8, ty + c.lg, labels[i]);
  }
}

// Bars with their value above and their label below.
void bars(const Canvas& c, const int y, const int barH, const uint32_t* values, const std::string* valueText,
          const std::string* labels, const int count) {
  const uint32_t top = std::max<uint32_t>(1, *std::max_element(values, values + count));
  const int left = c.x + kPad / 2;
  const int slot = (c.w - kPad) / count;
  const int barW = slot * 3 / 5;
  const int base = y + c.sm + barH;
  for (int i = 0; i < count; ++i) {
    const int x = left + i * slot + (slot - barW) / 2;
    const int h = values[i] ? std::max(4, static_cast<int>(uint64_t(values[i]) * barH / top)) : 0;
    if (h > 0) {
      c.r.fillRectDither(x, base - h, barW, h, Color::LightGray);
      c.r.drawRoundedRect(x, base - h, barW, h, 1, 4, true, true, false, false, true);
    } else {
      c.r.drawLine(x, base - 1, x + barW - 1, base - 1, true);
    }
    centred(c, SMALL_FONT_ID, left + i * slot - 2, slot + 4, base - h - c.sm, valueText[i]);
    centred(c, SMALL_FONT_ID, left + i * slot, slot, base + 2, labels[i]);
  }
}

int barsHeight(const Canvas& c, const int barH) { return c.sm + barH + 2 + c.sm; }

// Label, a thin bar and the value, one line per row inside a card (Time of Day, Day of Week).
void rowBars(const Canvas& c, int y, const int rowH, const int count, const std::string* labels, const uint32_t* values,
             const std::string* valueText) {
  uint32_t top = 1;
  int labelW = 0;
  int valueW = 0;
  for (int i = 0; i < count; ++i) {
    top = std::max(top, values[i]);
    labelW = std::max(labelW, widthOf(c, SMALL_FONT_ID, labels[i]));
    valueW = std::max(valueW, widthOf(c, SMALL_FONT_ID, valueText[i]));
  }
  const int barX = c.x + kPad + labelW + 12;
  const int barW = std::max(10, c.x + c.w - kPad - valueW - 12 - barX);
  for (int i = 0; i < count; ++i) {
    const int ty = y + (rowH - c.sm) / 2;
    text(c, SMALL_FONT_ID, c.x + kPad, ty, labels[i], labelW + 2);
    rightText(c, SMALL_FONT_ID, c.x + c.w - kPad, ty, valueText[i]);
    const int fill = values[i] ? std::max(4, static_cast<int>(uint64_t(barW) * values[i] / top)) : 0;
    const int by = y + (rowH - 8) / 2;
    if (fill > 0) c.r.fillRectDither(barX + 1, by + 1, fill - 2, 6, Color::LightGray);
    if (fill > 0) c.r.drawRoundedRect(barX, by, fill, 8, 1, 4, true);
    y += rowH;
  }
}

bool isAscii(const std::string& v) {
  for (const char ch : v) {
    if (static_cast<unsigned char>(ch) >= 0x80) return false;
  }
  return true;
}

std::string dur(const uint32_t seconds) {
  char b[24];
  formatCompactReadingDuration(seconds, b, sizeof(b));
  return b;
}

std::string minutesText(const uint32_t seconds) {
  if (seconds == 0) return "0m";
  return dur(seconds);
}

std::string number(const uint32_t value) {
  char b[16];
  if (value >= 10000) {
    snprintf(b, sizeof(b), "%luk", static_cast<unsigned long>((value + 500) / 1000));
  } else if (value >= 1000) {
    snprintf(b, sizeof(b), "%lu,%03lu", static_cast<unsigned long>(value / 1000),
             static_cast<unsigned long>(value % 1000));
  } else {
    snprintf(b, sizeof(b), "%lu", static_cast<unsigned long>(value));
  }
  return b;
}

std::string daysText(const uint32_t n) {
  char b[24];
  snprintf(b, sizeof(b), "%lu %s", static_cast<unsigned long>(n), n == 1 ? tr(STR_STATS_DAY) : tr(STR_STATS_DAYS));
  return b;
}

std::string dayLabel(const uint32_t dayIndex) {
  static constexpr StrId names[] = {StrId::STR_STATS_MON, StrId::STR_STATS_TUE, StrId::STR_STATS_WED,
                                    StrId::STR_STATS_THU, StrId::STR_STATS_FRI, StrId::STR_STATS_SAT,
                                    StrId::STR_STATS_SUN};
  ReadingStatsDate date;
  if (!readingStatsDateFromDayIndex(dayIndex, date)) return "";
  return I18N.get(names[readingStatsDayOfWeekIndex(date)]);
}

std::string languageName(const std::string& code) {
  const std::string prefix = code.substr(0, 2);
  if (prefix == "ja" || prefix == "jp") return tr(STR_INSIGHTS_JAPANESE);
  if (prefix == "en") return tr(STR_INSIGHTS_ENGLISH);
  if (prefix == "es") return tr(STR_INSIGHTS_SPANISH);
  return code;
}

std::string join(const std::initializer_list<std::string> parts) {
  std::string out;
  for (const auto& part : parts) {
    if (part.empty()) continue;
    if (!out.empty()) out += " \xC2\xB7 ";
    out += part;
  }
  return out;
}

std::string seriesLabel(const ReadingLog::Book& info) {
  if (info.series.empty()) return "";
  return info.seriesIndex.empty() ? info.series : info.series + " #" + info.seriesIndex;
}

// Everything one book's pages show, whether it is the open book or a Library row.
struct Figures {
  std::string title, author, subtitle;
  BookReadingStats stats;
  float percent = 0;
  bool finished = false;
  uint32_t left = 0;     // seconds; 0 = unknown
  uint32_t seconds = 0;  // reading time
  bool hasDaily = false;
  uint32_t daySeconds[7]{};
  bool hasExtras = false;
  uint32_t words = 0, highlights = 0, chars = 0, charSeconds = 0;
};

bool isFinished(const BookReadingStats& stats, const float percent) { return stats.isCompleted || percent >= 99.0f; }

uint32_t leftFor(const BookReadingStats& stats, const float percent, const uint32_t seconds, const bool hasEstimate,
                 const uint32_t estimate) {
  if (isFinished(stats, percent)) return 0;
  if (hasEstimate && estimate > 0) return estimate;
  if (stats.estimatedTimeLeftSeconds > 0) return stats.estimatedTimeLeftSeconds;
  if (percent <= 0.0f || seconds < 120) return 0;
  return static_cast<uint32_t>(static_cast<float>(seconds) * (100.0f - percent) / percent + 0.5f);
}

void fillFromRow(Figures& f, const InsightsData::BookRow& row) {
  f.hasDaily = true;
  for (int i = 0; i < 7; ++i) f.daySeconds[i] = row.daySeconds[i];
  f.hasExtras = true;
  f.words = row.savedWords;
  f.highlights = row.highlights;
  f.chars = row.chars;
  f.charSeconds = row.charSeconds;
}

const InsightsData::BookRow* findRow(const Model& m) {
  if (!m.insights) return nullptr;
  for (const auto& row : m.insights->books) {
    if ((m.syncPath && !m.syncPath->empty() && row.info.path == *m.syncPath) ||
        ((!m.syncPath || m.syncPath->empty()) && m.title && row.info.title == *m.title)) {
      return &row;
    }
  }
  return nullptr;
}

Figures currentBook(const Model& m) {
  Figures f;
  f.stats = *m.stats;
  f.title = m.title ? *m.title : "";
  f.percent = std::max(0.0f, m.percent);
  f.finished = isFinished(f.stats, m.percent);
  f.seconds = f.stats.totalReadingSeconds;
  const auto* row = findRow(m);
  if (row) fillFromRow(f, *row);
  f.left = leftFor(f.stats, m.percent, f.seconds, m.hasEstimate, m.estimateSeconds);
  return f;
}

Figures rowBook(const InsightsData::BookRow& row) {
  Figures f;
  f.stats = row.stats;
  f.title = row.info.title;
  f.author = row.info.author;
  f.subtitle = join({languageName(row.info.language), row.info.genre});
  f.percent = std::max(0.0f, row.percent);
  f.finished = isFinished(row.stats, row.percent);
  f.seconds = std::max(row.stats.totalReadingSeconds, row.loggedSeconds);
  f.left = leftFor(row.stats, row.percent, f.seconds, false, 0);
  fillFromRow(f, row);
  return f;
}

bool todayDate(ReadingStatsDateTime& now) { return getCurrentLocalReadingStatsDateTime(now) && now.isValid(); }

std::string timeLeftText(const uint32_t seconds) {
  char b[40];
  inkteaFormatTimeLeft(seconds, b, sizeof(b));
  return b;
}

// Title block above the progress tile; the open Library book also shows its author and language.
int drawBookHeading(const Canvas& c, int y, const Figures& f, const bool detail) {
  const int titleFont = c.r.filenameFontId(UI_12_FONT_ID);
  text(c, titleFont, c.x, y, f.title, c.w, detail && isAscii(f.title));
  y += c.lg + 2;
  if (detail) {
    if (!f.author.empty()) {
      text(c, c.r.filenameFontId(SMALL_FONT_ID), c.x, y, f.author, c.w);
      y += c.sm + 2;
    }
    if (!f.subtitle.empty()) {
      text(c, SMALL_FONT_ID, c.x, y, f.subtitle, c.w);
      y += c.sm + 2;
    }
  }
  return y + kGap;
}

int drawProgressTile(const Canvas& c, const int y, const Figures& f, const int h) {
  card(c, y, h);
  char pct[8];
  snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(f.percent + 0.5f));
  text(c, UI_12_FONT_ID, c.x + kPad, y + 12, pct, c.w / 2, true);
  std::string status;
  if (f.finished) {
    status = tr(STR_INSIGHTS_FINISHED);
  } else if (f.percent <= 0.0f && f.seconds == 0) {
    status = tr(STR_INKTEA_NOT_STARTED);
  } else if (f.left > 0) {
    status = timeLeftText(f.left);
  }
  if (!status.empty()) rightText(c, UI_10_FONT_ID, c.x + c.w - kPad, y + 12 + (c.lg - c.nm) / 2, status);
  meter(c, c.x + kPad, y + h - kPad - 12, c.w - 2 * kPad, f.finished ? 100.0f : f.percent);
  return y + h + kGap;
}

int drawTimeOfDay(const Canvas& c, const int y, const BookReadingStats& stats) {
  constexpr int rowH = 27;
  const int h = 8 + c.nm + 6 + 4 * rowH + 6;
  const int inner = titledCard(c, y, h, tr(STR_STATS_TIME_OF_DAY));
  uint32_t total = 0;
  for (const uint32_t v : stats.timeOfDaySeconds) total += v;
  if (total == 0) {
    centred(c, SMALL_FONT_ID, c.x, c.w, inner + (4 * rowH - c.sm) / 2, tr(STR_INSIGHTS_NO_DATA));
    return y + h + kGap;
  }
  const std::string labels[4] = {tr(STR_STATS_MORNING), tr(STR_STATS_AFTERNOON), tr(STR_STATS_EVENING),
                                 tr(STR_STATS_NIGHT)};
  std::string texts[4];
  for (int i = 0; i < 4; ++i) texts[i] = minutesText(stats.timeOfDaySeconds[i]);
  rowBars(c, inner, rowH, 4, labels, stats.timeOfDaySeconds.data(), texts);
  return y + h + kGap;
}

int drawDayOfWeek(const Canvas& c, const int y, const std::array<uint32_t, 7>& values) {
  constexpr int rowH = 24;
  const int h = 8 + c.nm + 6 + 7 * rowH + 6;
  const int inner = titledCard(c, y, h, tr(STR_STATS_DAY_OF_WEEK));
  const std::string labels[7] = {tr(STR_STATS_MON), tr(STR_STATS_TUE), tr(STR_STATS_WED), tr(STR_STATS_THU),
                                 tr(STR_STATS_FRI), tr(STR_STATS_SAT), tr(STR_STATS_SUN)};
  std::string texts[7];
  for (int i = 0; i < 7; ++i) texts[i] = minutesText(values[i]);
  rowBars(c, inner, rowH, 7, labels, values.data(), texts);
  return y + h + kGap;
}

void bookPage1(const Canvas& c, int y, const Figures& f, const bool clock, const bool detail) {
  y = drawBookHeading(c, y, f, detail);
  const uint32_t sessions = f.stats.sessionCount;
  const std::string timeRead = dur(f.seconds);
  const std::string perSession = sessions ? dur(f.stats.totalReadingSeconds / sessions) : "-";
  char pm[12];
  const float perMinute = f.stats.totalReadingSeconds > 60 ? static_cast<float>(f.stats.totalPagesTurned) * 60.0f /
                                                                 static_cast<float>(f.stats.totalReadingSeconds)
                                                           : 0.0f;
  if (perMinute > 0.0f)
    snprintf(pm, sizeof(pm), "%.1f", perMinute);
  else
    snprintf(pm, sizeof(pm), "-");

  if (!clock) {
    y = drawProgressTile(c, y, f, 100);
    constexpr int h = 118;
    const std::string a[2] = {timeRead, std::to_string(sessions)};
    const std::string la[2] = {tr(STR_INSIGHTS_TIME_READ), tr(STR_STATS_SESSIONS_LBL)};
    tiles(c, y, h, 2, a, la);
    y += h + kGap;
    const std::string b[2] = {perSession, pm};
    const std::string lb[2] = {tr(STR_INSIGHTS_PER_SESSION), tr(STR_STATS_PAGES_PER_MIN)};
    tiles(c, y, h, 2, b, lb);
    return;
  }

  y = drawProgressTile(c, y, f, 90);
  constexpr int h = 76;
  ReadingStatsDateTime now;
  const bool hasNow = todayDate(now);
  const ReadingStatsDate& start = f.stats.startDate;
  char date[24] = "-";
  formatReadingStatsShortDate(start, date, sizeof(date));
  std::string reading = "-";
  if (start.isValid()) {
    const ReadingStatsDate end =
        f.finished && f.stats.finishedDate.isValid() ? f.stats.finishedDate : (hasNow ? now.date : ReadingStatsDate{});
    if (end.isValid()) reading = daysText(readingSpanDaysElapsed(start, end));
  }
  char finish[24] = "-";
  const char* finishLabel = tr(STR_STATS_EST_FINISH_DATE);
  if (f.finished) {
    formatReadingStatsShortDate(f.stats.finishedDate, finish, sizeof(finish));
    finishLabel = tr(STR_STATS_FINISHED_DATE);
  } else if (f.left > 0 && f.seconds > 0 && start.isValid() && hasNow) {
    const uint32_t first = readingStatsDayIndex(start);
    const uint32_t today = readingStatsDayIndex(now.date);
    if (today >= first) {
      const uint64_t days = (uint64_t(f.left) * (today - first + 1) + f.seconds - 1) / f.seconds;
      ReadingStatsDate end;
      if (days < 3650 && readingStatsDateFromDayIndex(today + static_cast<uint32_t>(days), end)) {
        formatReadingStatsShortDate(end, finish, sizeof(finish));
      }
    }
  }
  const std::string a[3] = {date, reading, finish};
  const std::string la[3] = {tr(STR_STATS_STARTED), tr(STR_INKTEA_READING_FOR), finishLabel};
  tiles(c, y, h, 3, a, la);
  if (!detail) {
    TouchRegistry::getInstance().add(Rect(c.x, y, (c.w - 2 * kGap) / 3, h), BookStatsTouchTarget::StartedDaysStat,
                                     TouchRegistry::Item);
  }
  y += h + kGap;
  const std::string b[3] = {timeRead, std::to_string(sessions), perSession};
  const std::string lb[3] = {tr(STR_INSIGHTS_TIME_READ), tr(STR_STATS_SESSIONS_LBL), tr(STR_INSIGHTS_PER_SESSION)};
  tiles(c, y, h, 3, b, lb);
  y += h + kGap;
  const std::string d[1] = {pm};
  const std::string ld[1] = {tr(STR_STATS_PAGES_PER_MIN)};
  tiles(c, y, h, 1, d, ld);
  y += h + kGap;
  drawTimeOfDay(c, y, f.stats);
}

void bookPage2(const Canvas& c, int y, const Figures& f, const uint32_t today) {
  if (f.hasDaily) {
    uint32_t minutes[7];
    std::string values[7], days[7];
    uint32_t total = 0;
    for (int i = 0; i < 7; ++i) {
      minutes[i] = f.daySeconds[i];
      total += f.daySeconds[i];
      values[i] = minutesText(f.daySeconds[i]);
      days[i] = i == 6 ? tr(STR_STATS_TODAY_LBL) : dayLabel(today - 6 + i);
    }
    constexpr int barH = 60;
    const int h = 8 + c.nm + 6 + barsHeight(c, barH) + 8;
    const int inner = titledCard(c, y, h, tr(STR_INSIGHTS_BOOK_WEEK), dur(total));
    bars(c, inner, barH, minutes, values, days, 7);
    y += h + kGap;
  }
  y = drawDayOfWeek(c, y, f.stats.dayOfWeekSeconds);
  if (f.hasExtras) {
    std::string chars = "-";
    if (f.charSeconds >= 60) chars = number(static_cast<uint32_t>(uint64_t(f.chars) * 3600 / f.charSeconds));
    const std::string v[3] = {std::to_string(f.words), std::to_string(f.highlights), chars};
    const std::string l[3] = {tr(STR_INKTEA_WORDS_SAVED), tr(STR_INSIGHTS_HIGHLIGHTS_BOOK),
                              tr(STR_INKTEA_CHARS_PER_HOUR)};
    tiles(c, y, 76, 3, v, l);
  }
}

void habits(const Canvas& c, int y, const int bottom, const InsightsData& data) {
  const ReadingInsights& cal = data.calendar;
  const std::string v[3] = {daysText(cal.dayStreak), dur(cal.sevenDayAverageSeconds),
                            std::to_string(data.booksThisMonth)};
  const std::string l[3] = {tr(STR_INSIGHTS_DAY_STREAK), tr(STR_INSIGHTS_PER_DAY), tr(STR_INSIGHTS_MONTH_BOOKS)};
  tiles(c, y, 70, 3, v, l);
  y += 70 + kGap;

  uint32_t minutes[ReadingInsights::RECENT_DAYS];
  std::string values[ReadingInsights::RECENT_DAYS], days[ReadingInsights::RECENT_DAYS];
  uint32_t total = 0;
  for (int i = 0; i < ReadingInsights::RECENT_DAYS; ++i) {
    minutes[i] = cal.daySeconds[i];
    total += cal.daySeconds[i];
    values[i] = minutesText(cal.daySeconds[i]);
    days[i] = i == ReadingInsights::RECENT_DAYS - 1 ? tr(STR_STATS_TODAY_LBL)
                                                    : dayLabel(cal.today - (ReadingInsights::RECENT_DAYS - 1) + i);
  }
  constexpr int barH = 60;
  const int weekH = 8 + c.nm + 6 + barsHeight(c, barH) + 8;
  int inner = titledCard(c, y, weekH, tr(STR_INKTEA_LAST_7_DAYS), dur(total));
  bars(c, inner, barH, minutes, values, days, ReadingInsights::RECENT_DAYS);
  y += weekH + kGap;

  constexpr int weeks = 18;
  const int titleH = 8 + c.nm + 6;
  const int stride = std::min((c.w - 2 * kPad) / weeks, std::max(6, (bottom - y - titleH - 8) / 7));
  const int heatH = titleH + stride * 7 + 6;
  const int firstWeek = ReadingInsights::HEAT_WEEKS - weeks;
  int read = 0;
  int elapsed = 0;
  for (int cell = firstWeek * 7; cell < cal.heatElapsedDays; ++cell) {
    ++elapsed;
    if (cal.heatRead(cell)) ++read;
  }
  char note[48];
  snprintf(note, sizeof(note), tr(STR_INSIGHTS_DAYS_OF_FORMAT), read, elapsed);
  inner = titledCard(c, y, heatH, tr(STR_INSIGHTS_LAST_18_WEEKS), note);
  const int left = c.x + (c.w - (stride * weeks - 3)) / 2;
  for (int cell = firstWeek * 7; cell < cal.heatElapsedDays; ++cell) {
    const int x = left + (cell / 7 - firstWeek) * stride;
    const int cellY = inner + (cell % 7) * stride;
    if (cal.heatRead(cell)) c.r.fillRectDither(x, cellY, stride - 3, stride - 3, Color::DarkGray);
    c.r.drawRoundedRect(x, cellY, stride - 3, stride - 3, 1, 3, true);
  }
}

void totals(const Canvas& c, int y, const Model& m, const bool allDevices) {
  const GlobalReadingStats& s = allDevices ? *m.all : *m.device;
  const int headerH = c.nm + 10;
  text(c, UI_10_FONT_ID, c.x, y + 4, allDevices ? tr(STR_STATS_ALL_DEVICES_SCREEN) : tr(STR_STATS_THIS_DEVICE_SCREEN),
       c.w / 2, true);
  rightText(c, SMALL_FONT_ID, c.x + c.w, y + 4 + c.nm - c.sm, tr(STR_STATS_ALL_TIME));
  y += headerH + (m.hasClock ? 2 : 10);

  const uint32_t avg = s.totalSessions ? s.totalReadingSeconds / s.totalSessions : 0;
  char pm[12] = "-";
  if (s.totalReadingSeconds > 60) {
    snprintf(pm, sizeof(pm), "%.1f", static_cast<float>(s.totalPagesTurned) * 60.0f / s.totalReadingSeconds);
  }
  const std::string books = s.completedBooks ? std::to_string(s.completedBooks) : "-";
  const std::string readingTime = dur(s.totalReadingSeconds);
  if (!m.hasClock) {
    const std::string big[1] = {readingTime};
    const std::string lbig[1] = {tr(STR_STATS_TIME_LBL)};
    tiles(c, y, 118, 1, big, lbig);
    y += 118 + kGap;
    const std::string a[2] = {number(s.totalSessions), dur(avg)};
    const std::string la[2] = {tr(STR_STATS_SESSIONS_LBL), tr(STR_STATS_AVG_SESSION_LBL)};
    tiles(c, y, 118, 2, a, la);
    y += 118 + kGap;
    const std::string b[2] = {pm, books};
    const std::string lb[2] = {tr(STR_STATS_PAGES_PER_MIN), tr(STR_STATS_COMPLETED_LBL)};
    tiles(c, y, 118, 2, b, lb);
    return;
  }
  ReadingStatsDateTime now;
  const uint16_t streak = todayDate(now) ? s.currentReadingStreak(&now.date) : 0;
  const std::string a[3] = {readingTime, number(s.totalSessions), dur(avg)};
  const std::string la[3] = {tr(STR_STATS_TIME_LBL), tr(STR_STATS_SESSIONS_LBL), tr(STR_STATS_AVG_SESSION_LBL)};
  tiles(c, y, 63, 3, a, la);
  y += 63 + kGap;
  const std::string b[3] = {pm, streak ? daysText(streak) : "-", books};
  const std::string lb[3] = {tr(STR_STATS_PAGES_PER_MIN), tr(STR_STATS_READING_STREAK_LBL),
                             tr(STR_STATS_COMPLETED_LBL)};
  tiles(c, y, 63, 3, b, lb);
  y += 63 + kGap;
  BookReadingStats shell;
  shell.timeOfDaySeconds = s.timeOfDaySeconds;
  drawTimeOfDay(c, y, shell);
  const int todH = 8 + c.nm + 6 + 4 * 27 + 6;
  drawDayOfWeek(c, y + todH + kGap, s.dayOfWeekSeconds);
}

void libraryList(const Canvas& c, int y, const InsightsData& data, const State& state, const bool buttons) {
  const int rowH = 8 + c.lg + c.sm + 2 + 14 + c.sm + 8;
  const int total = std::min<int>(InsightsData::MAX_BOOKS, static_cast<int>(data.books.size()));
  const int first = state.sub * kRowsPerPage;
  for (int i = 0; i < kRowsPerPage && first + i < total; ++i) {
    const auto& book = data.books[first + i];
    TouchRegistry::getInstance().add(Rect(c.x, y, c.w, rowH), kRowBase + i, TouchRegistry::Item);
    c.r.drawRoundedRect(c.x, y, c.w, rowH, buttons && state.selected == i ? 3 : 1, kRadius, true);
    const int inner = c.w - 2 * kPad;
    int line = y + 8;
    text(c, c.r.filenameFontId(UI_12_FONT_ID), c.x + kPad, line, book.info.title, inner, isAscii(book.info.title));
    line += c.lg;
    text(c, c.r.filenameFontId(SMALL_FONT_ID), c.x + kPad, line,
         join({book.info.author, languageName(book.info.language), seriesLabel(book.info)}), inner);
    line += c.sm + 2;
    const float percent = std::max(0.0f, book.percent);
    const bool finished = isFinished(book.stats, book.percent);
    meter(c, c.x + kPad, line, inner, finished ? 100.0f : percent);
    line += 14;
    char summary[64];
    snprintf(summary, sizeof(summary), tr(STR_INSIGHTS_BOOK_ROW_FORMAT), static_cast<int>(percent),
             dur(book.monthSeconds).c_str());
    std::string remaining;
    if (finished) {
      remaining = tr(STR_INSIGHTS_FINISHED);
    } else {
      const uint32_t left =
          leftFor(book.stats, book.percent, std::max(book.stats.totalReadingSeconds, book.loggedSeconds), false, 0);
      if (left > 0) remaining = timeLeftText(left);
    }
    const int remainingW = widthOf(c, SMALL_FONT_ID, remaining);
    text(c, SMALL_FONT_ID, c.x + kPad, line, summary, inner - remainingW - 8);
    rightText(c, SMALL_FONT_ID, c.x + c.w - kPad, line, remaining);
    y += rowH + kGap;
  }
}

void librarySummary(const Canvas& c, int y, const InsightsData& data) {
  const bool other = data.languageSeconds[3] > 0;
  const int rows = other ? 4 : 3;
  const int rowH = 40;
  const int langH = 8 + c.nm + 6 + rows * rowH + 4;
  int inner = titledCard(c, y, langH, tr(STR_INSIGHTS_BY_LANGUAGE));
  const uint32_t all = std::max<uint32_t>(
      1, data.languageSeconds[0] + data.languageSeconds[1] + data.languageSeconds[2] + data.languageSeconds[3]);
  const StrId languages[] = {StrId::STR_INSIGHTS_JAPANESE, StrId::STR_INSIGHTS_ENGLISH, StrId::STR_INSIGHTS_SPANISH,
                             StrId::STR_INSIGHTS_OTHER};
  int labelW = 0;
  std::string values[4];
  int valueW = 0;
  for (int i = 0; i < rows; ++i) {
    labelW = std::max(labelW, widthOf(c, UI_10_FONT_ID, I18N.get(languages[i])));
    values[i] = dur(data.languageSeconds[i]);
    valueW = std::max(valueW, widthOf(c, UI_10_FONT_ID, values[i], true));
  }
  for (int i = 0; i < rows; ++i) {
    const int ty = inner + (rowH - c.nm) / 2 - 2;
    text(c, UI_10_FONT_ID, c.x + kPad, ty, I18N.get(languages[i]), labelW + 2);
    rightText(c, UI_10_FONT_ID, c.x + c.w - kPad, ty, values[i], true);
    const int mx = c.x + kPad + labelW + 12;
    meter(c, mx, inner + (rowH - 12) / 2 - 2, c.x + c.w - kPad - valueW - 12 - mx,
          static_cast<float>(data.languageSeconds[i]) * 100.0f / static_cast<float>(all));
    inner += rowH;
  }
  y += langH + kGap;

  const InsightsData::BookRow* inSeries = nullptr;
  for (const auto& book : data.books) {
    if (!book.info.series.empty()) {
      inSeries = &book;
      break;
    }
  }
  if (inSeries) {
    int count = 0;
    int finished = 0;
    for (const auto& book : data.books) {
      if (book.info.series != inSeries->info.series) continue;
      ++count;
      if (isFinished(book.stats, book.percent)) ++finished;
    }
    char note[48];
    snprintf(note, sizeof(note), tr(STR_INSIGHTS_SERIES_FORMAT), finished, count);
    const int h = 8 + c.nm + 6 + c.nm + 10;
    inner = titledCard(c, y, h, tr(STR_INSIGHTS_SERIES));
    const int noteW = widthOf(c, UI_10_FONT_ID, note, true);
    text(c, UI_10_FONT_ID, c.x + kPad, inner, inSeries->info.series, c.w - 3 * kPad - noteW);
    rightText(c, UI_10_FONT_ID, c.x + c.w - kPad, inner, note, true);
    y += h + kGap;
  }

  struct Author {
    const std::string* name = nullptr;
    uint32_t seconds = 0;
    int books = 0;
  } authors[2];
  for (size_t i = 0; i < data.books.size(); ++i) {
    const std::string& name = data.books[i].info.author;
    if (name.empty()) continue;
    bool seen = false;
    for (size_t k = 0; k < i; ++k) seen = seen || data.books[k].info.author == name;
    if (seen) continue;
    Author total{&name, 0, 0};
    for (const auto& book : data.books) {
      if (book.info.author != name || book.yearSeconds == 0) continue;
      total.seconds += book.yearSeconds;
      ++total.books;
    }
    if (total.seconds > authors[0].seconds) {
      authors[1] = authors[0];
      authors[0] = total;
    } else if (total.seconds > authors[1].seconds) {
      authors[1] = total;
    }
  }
  const int authorRows = (authors[0].seconds > 0) + (authors[1].seconds > 0);
  if (authorRows) {
    const int h = 8 + c.nm + 6 + authorRows * (c.nm + 6) + 6;
    inner = titledCard(c, y, h, tr(STR_INSIGHTS_AUTHORS));
    for (int i = 0; i < authorRows; ++i) {
      char value[48];
      snprintf(value, sizeof(value), tr(STR_INSIGHTS_AUTHOR_FORMAT), dur(authors[i].seconds).c_str(), authors[i].books);
      const int vw = widthOf(c, UI_10_FONT_ID, value, true);
      text(c, c.r.filenameFontId(UI_10_FONT_ID), c.x + kPad, inner, *authors[i].name, c.w - 3 * kPad - vw);
      rightText(c, UI_10_FONT_ID, c.x + c.w - kPad, inner, value, true);
      inner += c.nm + 6;
    }
  }
}

// A framed row: label on the left, value on the right.
void framedRow(const Canvas& c, const int y, const std::string& label, const std::string& value) {
  const int h = c.nm + 18;
  card(c, y, h);
  text(c, UI_10_FONT_ID, c.x + kPad, y + 9, label, c.w - 3 * kPad - widthOf(c, UI_12_FONT_ID, value, true));
  rightText(c, UI_12_FONT_ID, c.x + c.w - kPad, y + 9 + (c.nm - c.lg) / 2, value, true);
}

void japanese(const Canvas& c, int y, const InsightsData& data) {
  uint32_t chars = 0;
  uint32_t seconds = 0;
  uint32_t speed[InsightsData::WEEKS];
  uint32_t words[InsightsData::WEEKS];
  std::string speedText[InsightsData::WEEKS], wordText[InsightsData::WEEKS], weeks[InsightsData::WEEKS];
  for (int i = 0; i < InsightsData::WEEKS; ++i) {
    chars += data.weekChars[i];
    seconds += data.weekCharSeconds[i];
    speed[i] = data.weekCharSeconds[i] >= 60
                   ? static_cast<uint32_t>(uint64_t(data.weekChars[i]) * 36 / data.weekCharSeconds[i])
                   : 0;
    words[i] = data.weekWords[i];
    speedText[i] = std::to_string(speed[i]);
    wordText[i] = std::to_string(words[i]);
    weeks[i] = i == InsightsData::WEEKS - 1
                   ? tr(STR_INSIGHTS_NOW)
                   : std::string("-") + std::to_string(InsightsData::WEEKS - 1 - i) + tr(STR_INSIGHTS_WEEK_SUFFIX);
  }
  constexpr int barH = 56;
  const bool measured = seconds >= 60;
  const int speedH = 8 + c.nm + 6 + (measured ? c.lg + 6 + barsHeight(c, barH) + c.sm : c.nm + 4) + 8;
  int inner = titledCard(c, y, speedH, tr(STR_INSIGHTS_SPEED));
  if (measured) {
    char value[64];
    snprintf(value, sizeof(value), tr(STR_INSIGHTS_SPEED_FORMAT),
             static_cast<unsigned long>(uint64_t(chars) * 3600 / seconds));
    text(c, UI_12_FONT_ID, c.x + kPad, inner, value, c.w - 2 * kPad, true);
    inner += c.lg + 6;
    bars(c, inner, barH, speed, speedText, weeks, InsightsData::WEEKS);
    centred(c, SMALL_FONT_ID, c.x, c.w, inner + barsHeight(c, barH), tr(STR_INSIGHTS_SPEED_CHART));
  } else {
    centred(c, UI_10_FONT_ID, c.x, c.w, inner, tr(STR_INSIGHTS_NO_SPEED));
  }
  y += speedH + kGap;

  char perThousand[16] = "-";
  if (chars >= 500) {
    const uint32_t tenths = static_cast<uint32_t>(uint64_t(data.lookups) * 10000 / chars);
    snprintf(perThousand, sizeof(perThousand), "%lu.%lu", static_cast<unsigned long>(tenths / 10),
             static_cast<unsigned long>(tenths % 10));
  }
  const std::string v[2] = {number(data.weekChars[InsightsData::WEEKS - 1]), perThousand};
  const std::string l[2] = {tr(STR_INSIGHTS_CHARS_WEEK), tr(STR_INSIGHTS_LOOKUPS)};
  tiles(c, y, 66, 2, v, l);
  y += 66 + kGap;

  const int wordsH = 8 + c.nm + 6 + barsHeight(c, barH) + 8;
  char total[32];
  snprintf(total, sizeof(total), tr(STR_INSIGHTS_TOTAL_FORMAT), data.totalWords);
  inner = titledCard(c, y, wordsH, tr(STR_INSIGHTS_WORDS_SAVED), total);
  bars(c, inner, barH, words, wordText, weeks, InsightsData::WEEKS);
  y += wordsH + kGap;

  framedRow(c, y, tr(STR_INSIGHTS_HIGHLIGHTS_MONTH), std::to_string(data.monthHighlights));
  y += c.nm + 18 + kGap;
  framedRow(c, y, tr(STR_INSIGHTS_NOT_EXPORTED), std::to_string(data.wordsNotExported));
}

bool hasJapaneseData(const InsightsData& d) {
  if (d.languageSeconds[0] > 0 || d.totalWords > 0 || d.lookups > 0 || d.monthHighlights > 0) return true;
  for (int i = 0; i < InsightsData::WEEKS; ++i) {
    if (d.weekChars[i] > 0) return true;
  }
  return false;
}

const char* tabName(const Tab tab) {
  switch (tab) {
    case BOOK:
      return tr(STR_BOOK);
    case HABITS:
      return tr(STR_INKTEA_HABITS);
    case TOTALS:
      return tr(STR_INKTEA_TOTALS);
    case LIBRARY:
      return tr(STR_LIBRARY);
    default:
      return tr(STR_INSIGHTS_JAPANESE);
  }
}

void drawDots(GfxRenderer& renderer, const int current, const int count, const int bottom) {
  if (count <= 1) return;
  constexpr int d = 8;
  constexpr int pillW = 22;
  constexpr int gap = 8;
  const int total = pillW + (count - 1) * (d + gap);
  int x = (renderer.getScreenWidth() - total) / 2;
  const int y = bottom - d;
  for (int i = 0; i < count; ++i) {
    if (i == current) {
      renderer.fillRoundedRect(x, y, pillW, d, d / 2, Color::Black);
      x += pillW + gap;
    } else {
      renderer.drawRoundedRect(x, y, d, d, 1, d / 2, true);
      x += d + gap;
    }
  }
}
}  // namespace

int visibleTabs(const Model& m, Tab* out) {
  int n = 0;
  if (m.hasBook) out[n++] = BOOK;
  if (m.hasClock) out[n++] = HABITS;
  out[n++] = TOTALS;
  if (m.hasClock) {
    out[n++] = LIBRARY;
    if (m.insights && hasJapaneseData(*m.insights)) out[n++] = JAPANESE;
  }
  return n;
}

int pageCount(const Model& m, const State& s) {
  if (s.detail >= 0) return 2;
  switch (s.tab) {
    case BOOK:
      return m.hasClock ? 2 : 1;
    case TOTALS:
      return m.hasAllDevices ? 2 : 1;
    case LIBRARY: {
      if (!m.insights || m.insights->books.empty()) return 1;
      const int total = std::min<int>(InsightsData::MAX_BOOKS, static_cast<int>(m.insights->books.size()));
      return (total + kRowsPerPage - 1) / kRowsPerPage + 1;
    }
    default:
      return 1;
  }
}

void render(GfxRenderer& renderer, const MappedInputManager* mappedInput, const Model& m, const State& s) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int hintReserve = UITheme::getButtonHintsReserve(renderer);
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, hintReserve > 0, false);
  const bool open = s.detail >= 0 && m.insights && s.detail < static_cast<int>(m.insights->books.size());
  const bool touch = mappedInput && mappedInput->hasTouchHardware();
  const bool showEdit = touch && m.canEdit && s.tab == BOOK && !open;
  const bool showSync = touch && m.canSync && s.tab == TOTALS && !open;
  const char* title = open ? tr(STR_BOOK) : tr(STR_READING_STATS);
  int y;
  if (touch) {
    const Rect header = TouchHeaderBackButton::compactHeaderRect(renderer);
    TouchHeaderBackButton::drawCompact(renderer, title, false, false, TouchHeaderBackButton::TITLE_VERTICAL_OFFSET,
                                       showEdit || showSync ? TouchHeaderBackButton::TRAILING_ACTION_RESERVE : 0);
    if (showEdit || showSync) {
      const freeink::Icon& icon = showEdit ? icon_ik_edit_24 : icon_ik_sync_24;
      TouchHeaderBackButton::drawTrailingIcon(renderer, header, icon);
      TouchRegistry::getInstance().add(TouchHeaderBackButton::trailingTouchRect(header),
                                       showEdit ? kHeaderEdit : BookStatsTouchTarget::SyncAll, TouchRegistry::Item);
    }
    if (showEdit) {
      const auto back = TouchHeaderBackButton::layout(header);
      const int iconBottom = back.iconRect.y + (back.iconRect.height + TouchHeaderBackButton::ICON_SIZE) / 2;
      const int offset = std::clamp(TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, 0,
                                    std::max(0, header.y + header.height - iconBottom));
      const int baseline = back.iconRect.y + offset +
                           std::max(0, (back.iconRect.height - renderer.getLineHeight(UI_12_FONT_ID)) / 2) +
                           renderer.getFontAscenderSize(UI_12_FONT_ID);
      drawHeaderDateAtBaseline(renderer, header.x + header.width - TouchHeaderBackButton::TRAILING_ACTION_RESERVE,
                               baseline);
    }
    y = header.y + header.height;
  } else {
    const Rect header = UITheme::getHeaderRect(renderer, CompactHeader::height(metrics), safe);
    CompactHeader::drawTitle(renderer, title, false, &header);
    y = header.y + header.height;
  }
  const Canvas c{renderer,
                 safe.x + kMargin,
                 safe.width - 2 * kMargin,
                 renderer.getLineHeight(SMALL_FONT_ID),
                 renderer.getLineHeight(UI_10_FONT_ID),
                 renderer.getLineHeight(UI_12_FONT_ID)};
  const int bottom = safe.y + safe.height - kDotsClearance;
  const uint32_t today = m.insights ? m.insights->calendar.today : 0;

  if (open) {
    const Figures f = rowBook(m.insights->books[s.detail]);
    y += kGap;
    if (s.sub == 0) {
      bookPage1(c, y, f, true, true);
    } else {
      bookPage2(c, y, f, today);
    }
  } else {
    Tab tabs[TAB_COUNT];
    const int count = visibleTabs(m, tabs);
    int weights[TAB_COUNT];
    int weightSum = 0;
    for (int i = 0; i < count; ++i) {
      weights[i] = widthOf(c, UI_10_FONT_ID, tabName(tabs[i]), true) + 20;
      weightSum += weights[i];
    }
    int tabX = c.x;
    for (int i = 0; i < count; ++i) {
      const int tabW = i == count - 1 ? c.x + c.w - tabX : c.w * weights[i] / weightSum;
      const Rect rect{tabX, y, tabW, kTabH};
      tabX += tabW;
      TouchRegistry::getInstance().add(rect, kTabBase + i, TouchRegistry::Item);
      const std::string name = tabName(tabs[i]);
      const bool active = s.tab == tabs[i];
      centred(c, UI_10_FONT_ID, rect.x, rect.width, rect.y + (kTabH - c.nm) / 2 - 2, name, active);
      if (active) {
        const int barW = widthOf(c, UI_10_FONT_ID, name, true) + 16;
        renderer.fillRoundedRect(rect.x + (tabW - barW) / 2, rect.y + kTabH - 4, barW, 3, 1, Color::Black);
      }
    }
    renderer.drawLine(c.x, y + kTabH, c.x + c.w, y + kTabH, true);
    y += kTabH + kGap;
    switch (s.tab) {
      case BOOK:
        if (s.sub == 0) {
          bookPage1(c, y, currentBook(m), m.hasClock, false);
        } else {
          bookPage2(c, y, currentBook(m), today);
        }
        break;
      case HABITS:
        if (m.insights) habits(c, y, bottom, *m.insights);
        break;
      case TOTALS:
        totals(c, y, m, s.sub == 1 && m.hasAllDevices);
        break;
      case LIBRARY:
        if (!m.insights || m.insights->books.empty()) {
          centred(c, UI_10_FONT_ID, c.x, c.w, y + 80, tr(STR_INSIGHTS_NO_DATA));
        } else if (s.sub == pageCount(m, s) - 1) {
          librarySummary(c, y, *m.insights);
        } else {
          libraryList(c, y, *m.insights, s, ButtonFocus::shown());
        }
        break;
      default:
        if (m.insights) japanese(c, y, *m.insights);
        break;
    }
  }
  drawDots(renderer, s.sub, pageCount(m, s), safe.y + safe.height - 12);

  if (hintReserve > 0 && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)), "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}

namespace {
void dateField(const Canvas& c, const int x, const int y, const int w, const int h, const std::string& value,
               const bool selected, const int id, const bool touch) {
  if (touch) TouchRegistry::getInstance().add(Rect(x, y, w, h), id, TouchRegistry::Item);
  c.r.drawRoundedRect(x, y, w, h, selected ? 2 : 1, kRadius, true);
  centred(c, UI_12_FONT_ID, x, w, y + (h - c.lg) / 2, value);
}

void pill(const Canvas& c, const int x, const int y, const int w, const int h, const char* label, const int id,
          const bool touch) {
  if (touch) TouchRegistry::getInstance().add(Rect(x, y, w, h), id, TouchRegistry::Item);
  c.r.drawRoundedRect(x, y, w, h, 1, h / 2, true);
  centred(c, UI_12_FONT_ID, x, w, y + (h - c.lg) / 2, label, true);
}
}  // namespace

void renderEdit(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& title,
                const BookReadingStats& stats, const int selectedField) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int hintReserve = UITheme::getButtonHintsReserve(renderer);
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, hintReserve > 0, false);
  const bool touch = mappedInput && mappedInput->hasTouchHardware();
  int y;
  if (touch) {
    TouchHeaderBackButton::drawCompact(renderer, tr(STR_INKTEA_EDIT_DATES), false, false,
                                       TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, 0);
    const Rect header = TouchHeaderBackButton::compactHeaderRect(renderer);
    y = header.y + header.height;
  } else {
    const Rect header = UITheme::getHeaderRect(renderer, CompactHeader::height(metrics), safe);
    CompactHeader::drawTitle(renderer, tr(STR_INKTEA_EDIT_DATES), false, &header);
    y = header.y + header.height;
  }
  const Canvas c{renderer,
                 safe.x + kMargin,
                 safe.width - 2 * kMargin,
                 renderer.getLineHeight(SMALL_FONT_ID),
                 renderer.getLineHeight(UI_10_FONT_ID),
                 renderer.getLineHeight(UI_12_FONT_ID)};
  y += kGap;
  text(c, renderer.filenameFontId(UI_12_FONT_ID), c.x, y, title, c.w);
  y += c.lg + 4;

  constexpr int fieldH = 46;
  constexpr int clearW = 64;
  constexpr int monthW = 110;
  constexpr int dayW = 70;
  constexpr int yearW = 98;
  const int fieldX = c.x + 72;
  const int clearX = c.x + c.w - clearW;
  const auto block = [&](const char* label, const ReadingStatsDate& date, const bool set, const int firstField,
                         const int clearId) {
    text(c, UI_10_FONT_ID, c.x, y, label, c.w, true);
    y += c.nm + 6;
    char month[8], day[8] = "-", year[8] = "-";
    formatReadingStatsMonthToken(set ? date : ReadingStatsDate{}, month, sizeof(month));
    if (set) {
      snprintf(day, sizeof(day), "%u", static_cast<unsigned>(date.day));
      snprintf(year, sizeof(year), "%u", static_cast<unsigned>(date.year));
    }
    dateField(c, fieldX, y, monthW, fieldH, month, selectedField == firstField,
              BookStatsTouchTarget::dateField(firstField), touch);
    dateField(c, fieldX + monthW + kGap, y, dayW, fieldH, day, selectedField == firstField + 1,
              BookStatsTouchTarget::dateField(firstField + 1), touch);
    dateField(c, fieldX + monthW + dayW + 2 * kGap, y, yearW, fieldH, year, selectedField == firstField + 2,
              BookStatsTouchTarget::dateField(firstField + 2), touch);
    if (set) {
      if (touch) TouchRegistry::getInstance().add(Rect(clearX, y, clearW, fieldH), clearId, TouchRegistry::Item);
      c.r.drawRoundedRect(clearX, y, clearW, fieldH, 1, 12, true);
      centred(c, SMALL_FONT_ID, clearX, clearW, y + (fieldH - c.sm) / 2, tr(STR_CLEAR_BUTTON));
    } else {
      text(c, SMALL_FONT_ID, fieldX + monthW + dayW + yearW + 3 * kGap + 4, y + (fieldH - c.sm) / 2, tr(STR_NOT_SET),
           clearX + clearW - (fieldX + monthW + dayW + yearW + 3 * kGap + 4));
    }
    y += fieldH + 14;
  };
  block(tr(STR_STATS_START_DATE), stats.startDate, stats.startDate.isValid(), 0, kClearStart);
  const bool finishedSet = stats.isCompleted && stats.finishedDate.isValid();
  block(tr(STR_STATS_FINISHED_DATE), stats.finishedDate, finishedSet, 3, kClearFinished);

  if (touch) {
    constexpr int pillW = 118;
    constexpr int pillH = 54;
    const int px = c.x + (c.w - 2 * pillW - 16) / 2;
    pill(c, px, y + 6, pillW, pillH, "-", BookStatsTouchTarget::DateAdjustDown, true);
    pill(c, px + pillW + 16, y + 6, pillW, pillH, "+", BookStatsTouchTarget::DateAdjustUp, true);
    const int bottom = safe.y + safe.height - 100;
    const int buttonH = 44;
    const char* labels[] = {tr(STR_SAVE), tr(STR_CANCEL)};
    const int ids[] = {BookStatsTouchTarget::DateSave, BookStatsTouchTarget::DateCancel};
    for (int i = 0; i < 2; ++i) {
      const int by = bottom - (2 - i) * buttonH - (1 - i) * kGap;
      TouchRegistry::getInstance().add(Rect(c.x, by, c.w, buttonH), ids[i], TouchRegistry::Item);
      c.r.drawRoundedRect(c.x, by, c.w, buttonH, 1, 12, true);
      centred(c, UI_10_FONT_ID, c.x, c.w, by + (buttonH - c.nm) / 2, labels[i], true);
    }
  }
  if (hintReserve > 0 && mappedInput) {
    const auto labels = mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)), tr(STR_NEXT_FIELD),
                                               tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}
}  // namespace InkteaStatsView
