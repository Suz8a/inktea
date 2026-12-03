#include "InsightsView.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "components/ButtonFocus.h"
#include "components/CompactHeader.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace InsightsView {
namespace {
constexpr int kMargin = 16;
constexpr int kPad = 14;
constexpr int kGap = 8;
constexpr int kRadius = 16;
constexpr int kTabH = 44;
constexpr int kDotsClearance = 18;

struct Canvas {
  GfxRenderer& renderer;
  int x;
  int width;
  int small;   // line height of SMALL_FONT
  int normal;  // of UI_10
  int large;   // of UI_12
};

void text(const Canvas& c, const int font, const int x, const int y, const std::string& value, const int maxWidth,
          const bool bold = false) {
  const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const std::string shown = c.renderer.truncatedText(font, value.c_str(), std::max(1, maxWidth), style);
  c.renderer.drawText(font, x, y, shown.c_str(), true, style);
}

int widthOf(const Canvas& c, const int font, const std::string& value, const bool bold = false) {
  return c.renderer.getTextWidth(font, value.c_str(), bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
}

void centred(const Canvas& c, const int font, const int x, const int w, const int y, const std::string& value,
             const bool bold = false) {
  const int textW = std::min(w, widthOf(c, font, value, bold));
  text(c, font, x + (w - textW) / 2, y, value, w, bold);
}

// A label on the left and a value on the right of one line.
void pair(const Canvas& c, const int y, const std::string& label, const std::string& value) {
  const int valueW = widthOf(c, UI_10_FONT_ID, value, true);
  text(c, UI_10_FONT_ID, c.x + kPad, y, label, c.width - 3 * kPad - valueW);
  text(c, UI_10_FONT_ID, c.x + c.width - kPad - valueW, y, value, valueW + 2, true);
}

void card(const Canvas& c, const int y, const int h) {
  c.renderer.drawRoundedRect(c.x, y, c.width, h, 1, kRadius, true);
}

// A card with a title line; returns where its content starts.
int titledCard(const Canvas& c, const int y, const int h, const std::string& title, const std::string& note = "") {
  card(c, y, h);
  const int noteW = note.empty() ? 0 : widthOf(c, SMALL_FONT_ID, note);
  text(c, UI_10_FONT_ID, c.x + kPad, y + 8, title, c.width - 3 * kPad - noteW, true);
  if (noteW) text(c, SMALL_FONT_ID, c.x + c.width - kPad - noteW, y + 8 + c.normal - c.small, note, noteW + 2);
  return y + 8 + c.normal + 6;
}

void meter(const Canvas& c, const int x, const int y, const int w, const float percent) {
  constexpr int h = 12;
  const int filled = static_cast<int>(std::clamp(percent, 0.0f, 100.0f) * static_cast<float>(w - 4) / 100.0f);
  if (filled > 0) c.renderer.fillRectDither(x + 2, y + 2, filled, h - 4, Color::LightGray);
  c.renderer.drawRoundedRect(x, y, w, h, 1, h / 2, true);
}

// Bars with their value above and their label below.
void bars(const Canvas& c, const int y, const int barH, const uint32_t* values, const std::string* labels,
          const int count) {
  const uint32_t top = std::max<uint32_t>(1, *std::max_element(values, values + count));
  const int left = c.x + kPad / 2;
  const int slot = (c.width - kPad) / count;
  const int barW = slot * 3 / 5;
  const int base = y + c.small + barH;
  for (int i = 0; i < count; ++i) {
    const int x = left + i * slot + (slot - barW) / 2;
    const int h = values[i] ? std::max(4, static_cast<int>(uint64_t(values[i]) * barH / top)) : 0;
    if (h > 0) {
      c.renderer.fillRectDither(x, base - h, barW, h, Color::LightGray);
      c.renderer.drawRoundedRect(x, base - h, barW, h, 1, 4, true, true, false, false, true);
    } else {
      c.renderer.drawLine(x, base - 1, x + barW - 1, base - 1, true);
    }
    char number[16];
    snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(values[i]));
    centred(c, SMALL_FONT_ID, left + i * slot, slot, base - h - c.small, number);
    centred(c, SMALL_FONT_ID, left + i * slot, slot, base + 2, labels[i]);
  }
}

int barsHeight(const Canvas& c, const int barH) { return c.small + barH + 2 + c.small; }

// Side by side figures, each in its own card.
void figures(const Canvas& c, const int y, const int h, const std::string* values, const std::string* labels,
             const int count) {
  const int w = (c.width - (count - 1) * kGap) / count;
  for (int i = 0; i < count; ++i) {
    const int x = c.x + i * (w + kGap);
    c.renderer.drawRoundedRect(x, y, w, h, 1, kRadius, true);
    const int textY = y + (h - c.large - c.small) / 2;
    centred(c, UI_12_FONT_ID, x + 4, w - 8, textY, values[i], true);
    centred(c, SMALL_FONT_ID, x + 4, w - 8, textY + c.large, labels[i]);
  }
}

std::string duration(const uint32_t seconds) {
  if (seconds == 0) return "0m";
  char buffer[24];
  formatCompactReadingDuration(seconds, buffer, sizeof(buffer));
  return buffer;
}

std::string number(const uint32_t value) {
  char buffer[16];
  if (value >= 10000) {
    snprintf(buffer, sizeof(buffer), "%luk", static_cast<unsigned long>((value + 500) / 1000));
  } else {
    snprintf(buffer, sizeof(buffer), "%lu", static_cast<unsigned long>(value));
  }
  return buffer;
}

std::string languageName(const std::string& code) {
  const std::string prefix = code.substr(0, 2);
  if (prefix == "ja" || prefix == "jp") return tr(STR_INSIGHTS_JAPANESE);
  if (prefix == "en") return tr(STR_INSIGHTS_ENGLISH);
  if (prefix == "es") return tr(STR_INSIGHTS_SPANISH);
  return code;
}

std::string seriesLabel(const ReadingLog::Book& info) {
  if (info.series.empty()) return "";
  return info.seriesIndex.empty() ? info.series : info.series + " #" + info.seriesIndex;
}

std::string join(const std::initializer_list<std::string> parts) {
  std::string out;
  for (const auto& part : parts) {
    if (part.empty()) continue;
    if (!out.empty()) out += " - ";
    out += part;
  }
  return out;
}

uint32_t readingSeconds(const InsightsData::BookRow& book) {
  return std::max(book.stats.totalReadingSeconds, book.loggedSeconds);
}

// The reader's own estimate, else one from the share read so far.
uint32_t timeLeft(const InsightsData::BookRow& book) {
  if (book.stats.isCompleted || book.percent >= 99.0f) return 0;
  if (book.stats.estimatedTimeLeftSeconds > 0) return book.stats.estimatedTimeLeftSeconds;
  const uint32_t seconds = readingSeconds(book);
  if (book.percent < 1.0f || seconds < 600) return 0;
  return static_cast<uint32_t>(static_cast<float>(seconds) * (100.0f - book.percent) / book.percent);
}

void overview(const Canvas& c, int y, const int bottom, const InsightsData& data) {
  const ReadingInsights& calendar = data.calendar;
  const std::string values[] = {std::to_string(calendar.dayStreak), duration(calendar.sevenDayAverageSeconds),
                                std::to_string(data.booksThisMonth)};
  const std::string labels[] = {tr(STR_INSIGHTS_DAY_STREAK), tr(STR_INSIGHTS_PER_DAY), tr(STR_INSIGHTS_MONTH_BOOKS)};
  const int figureH = c.large + c.small + 16;
  figures(c, y, figureH, values, labels, 3);
  y += figureH + kGap;

  uint32_t minutes[ReadingInsights::RECENT_DAYS];
  std::string days[ReadingInsights::RECENT_DAYS];
  uint32_t total = 0;
  const StrId dayNames[] = {StrId::STR_STATS_MON, StrId::STR_STATS_TUE, StrId::STR_STATS_WED, StrId::STR_STATS_THU,
                            StrId::STR_STATS_FRI, StrId::STR_STATS_SAT, StrId::STR_STATS_SUN};
  for (int i = 0; i < ReadingInsights::RECENT_DAYS; ++i) {
    minutes[i] = (calendar.daySeconds[i] + 30) / 60;
    total += calendar.daySeconds[i];
    ReadingStatsDate date;
    if (readingStatsDateFromDayIndex(calendar.today - (ReadingInsights::RECENT_DAYS - 1) + i, date)) {
      days[i] = I18N.get(dayNames[readingStatsDayOfWeekIndex(date)]);
    }
  }
  constexpr int barH = 60;
  const int weekH = 8 + c.normal + 6 + barsHeight(c, barH) + 8;
  int inner = titledCard(c, y, weekH, tr(STR_INSIGHTS_MINUTES_WEEK), duration(total));
  bars(c, inner, barH, minutes, days, ReadingInsights::RECENT_DAYS);
  y += weekH + kGap;

  const bool other = data.languageSeconds[3] > 0;
  const int rows = other ? 4 : 3;
  const int rowH = c.normal + 18;
  const int languageH = 8 + c.normal + 6 + rows * rowH + 4;
  inner = titledCard(c, y, languageH, tr(STR_INSIGHTS_BY_LANGUAGE));
  const uint32_t all = std::max<uint32_t>(
      1, data.languageSeconds[0] + data.languageSeconds[1] + data.languageSeconds[2] + data.languageSeconds[3]);
  const StrId languages[] = {StrId::STR_INSIGHTS_JAPANESE, StrId::STR_INSIGHTS_ENGLISH, StrId::STR_INSIGHTS_SPANISH,
                             StrId::STR_INSIGHTS_OTHER};
  for (int i = 0; i < rows; ++i) {
    pair(c, inner, I18N.get(languages[i]), duration(data.languageSeconds[i]));
    meter(c, c.x + kPad, inner + c.normal + 1, c.width - 2 * kPad,
          static_cast<float>(data.languageSeconds[i]) * 100.0f / static_cast<float>(all));
    inner += rowH;
  }
  y += languageH + kGap;

  // The calendar takes what is left.
  constexpr int weeks = 18;
  const int titleH = 8 + c.normal + 6;
  const int stride = std::min((c.width - 2 * kPad) / weeks, std::max(6, (bottom - y - titleH - 8) / 7));
  const int heatH = titleH + stride * 7 + 6;
  const int firstWeek = ReadingInsights::HEAT_WEEKS - weeks;
  int read = 0;
  int elapsed = 0;
  for (int cell = firstWeek * 7; cell < calendar.heatElapsedDays; ++cell) {
    ++elapsed;
    if (calendar.heatRead(cell)) ++read;
  }
  char note[48];
  snprintf(note, sizeof(note), tr(STR_INSIGHTS_DAYS_OF_FORMAT), read, elapsed);
  inner = titledCard(c, y, heatH, tr(STR_INSIGHTS_LAST_18_WEEKS), note);
  const int left = c.x + (c.width - (stride * weeks - 3)) / 2;
  for (int cell = firstWeek * 7; cell < calendar.heatElapsedDays; ++cell) {
    const int x = left + (cell / 7 - firstWeek) * stride;
    const int cellY = inner + (cell % 7) * stride;
    if (calendar.heatRead(cell)) c.renderer.fillRectDither(x, cellY, stride - 3, stride - 3, Color::DarkGray);
    c.renderer.drawRoundedRect(x, cellY, stride - 3, stride - 3, 1, 3, true);
  }
}

void books(const Canvas& c, int y, const int bottom, const InsightsData& data, const State& state, Targets& targets,
           const bool buttons) {
  if (data.books.empty()) {
    centred(c, UI_10_FONT_ID, c.x, c.width, y + 80, tr(STR_INSIGHTS_NO_DATA));
    return;
  }
  // Series of the most read book that has one, and this year's authors, below the list.
  const InsightsData::BookRow* inSeries = nullptr;
  for (const auto& book : data.books) {
    if (!book.info.series.empty()) {
      inSeries = &book;
      break;
    }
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
  const int authorsH = authorRows ? 8 + c.normal + 6 + authorRows * (c.normal + 4) + 6 : 0;
  const int seriesH = inSeries ? 8 + c.normal + 6 + c.normal + 10 : 0;
  const int rowH = 8 + c.large + c.small + 16 + c.small + 8;
  const int room = bottom - y - (authorsH ? authorsH + kGap : 0) - (seriesH ? seriesH + kGap : 0);
  const int rows =
      std::clamp((room + kGap) / (rowH + kGap), 1, std::min<int>(MAX_ROWS, static_cast<int>(data.books.size())));
  targets.rowCount = rows;
  for (int i = 0; i < rows; ++i) {
    const auto& book = data.books[i];
    targets.rows[i] = Rect{c.x, y, c.width, rowH};
    c.renderer.drawRoundedRect(c.x, y, c.width, rowH, buttons && state.selected == i ? 3 : 1, kRadius, true);
    const int inner = c.width - 2 * kPad;
    int line = y + 8;
    text(c, UI_12_FONT_ID, c.x + kPad, line, book.info.title, inner, true);
    line += c.large;
    text(c, SMALL_FONT_ID, c.x + kPad, line,
         join({book.info.author, languageName(book.info.language), seriesLabel(book.info)}), inner);
    line += c.small + 2;
    meter(c, c.x + kPad, line, inner, std::max(0.0f, book.percent));
    line += 14;
    char summary[64];
    snprintf(summary, sizeof(summary), tr(STR_INSIGHTS_BOOK_ROW_FORMAT), static_cast<int>(std::max(0.0f, book.percent)),
             duration(book.monthSeconds).c_str());
    const uint32_t left = timeLeft(book);
    std::string remaining;
    if (book.stats.isCompleted || book.percent >= 99.0f) {
      remaining = tr(STR_INSIGHTS_FINISHED);
    } else if (left > 0) {
      char buffer[48];
      snprintf(buffer, sizeof(buffer), tr(STR_INSIGHTS_LEFT_FORMAT), duration(left).c_str());
      remaining = buffer;
    }
    const int remainingW = widthOf(c, SMALL_FONT_ID, remaining, true);
    text(c, SMALL_FONT_ID, c.x + kPad, line, summary, inner - remainingW - 8);
    text(c, SMALL_FONT_ID, c.x + c.width - kPad - remainingW, line, remaining, remainingW + 2, true);
    y += rowH + kGap;
  }
  if (inSeries) {
    int count = 0;
    int finished = 0;
    for (const auto& book : data.books) {
      if (book.info.series != inSeries->info.series) continue;
      ++count;
      if (book.stats.isCompleted || book.percent >= 99.0f) ++finished;
    }
    char note[48];
    snprintf(note, sizeof(note), tr(STR_INSIGHTS_SERIES_FORMAT), finished, count);
    const int inner = titledCard(c, y, seriesH, tr(STR_INSIGHTS_SERIES));
    pair(c, inner, inSeries->info.series, note);
    y += seriesH + kGap;
  }
  if (authorsH) {
    int inner = titledCard(c, y, authorsH, tr(STR_INSIGHTS_AUTHORS));
    for (int i = 0; i < authorRows; ++i) {
      char value[48];
      snprintf(value, sizeof(value), tr(STR_INSIGHTS_AUTHOR_FORMAT), duration(authors[i].seconds).c_str(),
               authors[i].books);
      pair(c, inner, *authors[i].name, value);
      inner += c.normal + 4;
    }
  }
}

void japanese(const Canvas& c, int y, const InsightsData& data) {
  uint32_t chars = 0;
  uint32_t seconds = 0;
  uint32_t speed[InsightsData::WEEKS];
  uint32_t words[InsightsData::WEEKS];
  std::string weeks[InsightsData::WEEKS];
  for (int i = 0; i < InsightsData::WEEKS; ++i) {
    chars += data.weekChars[i];
    seconds += data.weekCharSeconds[i];
    speed[i] = data.weekCharSeconds[i] >= 60
                   ? static_cast<uint32_t>(uint64_t(data.weekChars[i]) * 36 / data.weekCharSeconds[i])
                   : 0;  // hundreds of characters per hour
    words[i] = data.weekWords[i];
    weeks[i] = i == InsightsData::WEEKS - 1
                   ? tr(STR_INSIGHTS_NOW)
                   : std::string("-") + std::to_string(InsightsData::WEEKS - 1 - i) + tr(STR_INSIGHTS_WEEK_SUFFIX);
  }
  constexpr int barH = 56;
  const bool measured = seconds >= 60;
  const int speedH = 8 + c.normal + 6 + (measured ? c.large + 6 + barsHeight(c, barH) + c.small : c.normal + 4) + 8;
  int inner = titledCard(c, y, speedH, tr(STR_INSIGHTS_SPEED));
  if (measured) {
    char value[64];
    snprintf(value, sizeof(value), tr(STR_INSIGHTS_SPEED_FORMAT),
             static_cast<unsigned long>(uint64_t(chars) * 3600 / seconds));
    text(c, UI_12_FONT_ID, c.x + kPad, inner, value, c.width - 2 * kPad, true);
    inner += c.large + 6;
    bars(c, inner, barH, speed, weeks, InsightsData::WEEKS);
    centred(c, SMALL_FONT_ID, c.x, c.width, inner + barsHeight(c, barH), tr(STR_INSIGHTS_SPEED_CHART));
  } else {
    centred(c, UI_10_FONT_ID, c.x, c.width, inner, tr(STR_INSIGHTS_NO_SPEED));
  }
  y += speedH + kGap;

  char perThousand[16] = "-";
  if (chars >= 500) {
    const uint32_t tenths = static_cast<uint32_t>(uint64_t(data.lookups) * 10000 / chars);
    snprintf(perThousand, sizeof(perThousand), "%lu.%lu", static_cast<unsigned long>(tenths / 10),
             static_cast<unsigned long>(tenths % 10));
  }
  const std::string values[] = {number(data.weekChars[InsightsData::WEEKS - 1]), perThousand};
  const std::string labels[] = {tr(STR_INSIGHTS_CHARS_WEEK), tr(STR_INSIGHTS_LOOKUPS)};
  const int figureH = c.large + c.small + 16;
  figures(c, y, figureH, values, labels, 2);
  y += figureH + kGap;

  const int wordsH = 8 + c.normal + 6 + barsHeight(c, barH) + 8;
  char total[32];
  snprintf(total, sizeof(total), tr(STR_INSIGHTS_TOTAL_FORMAT), data.totalWords);
  inner = titledCard(c, y, wordsH, tr(STR_INSIGHTS_WORDS_SAVED), total);
  bars(c, inner, barH, words, weeks, InsightsData::WEEKS);
  y += wordsH + kGap;

  const int lastH = 2 * (c.normal + 6) + 14;
  card(c, y, lastH);
  pair(c, y + 10, tr(STR_INSIGHTS_HIGHLIGHTS_MONTH), std::to_string(data.monthHighlights));
  pair(c, y + 10 + c.normal + 6, tr(STR_INSIGHTS_NOT_EXPORTED), std::to_string(data.wordsNotExported));
}

void detail(const Canvas& c, int y, const InsightsData& data, const InsightsData::BookRow& book) {
  text(c, UI_12_FONT_ID, c.x, y, book.info.title, c.width, true);
  y += c.large + 2;
  text(c, UI_10_FONT_ID, c.x, y, book.info.author, c.width);
  y += c.normal;
  text(c, SMALL_FONT_ID, c.x, y, join({seriesLabel(book.info), languageName(book.info.language), book.info.genre}),
       c.width);
  y += c.small + kGap;

  const ReadingStatsDate& started = book.stats.startDate;
  char date[24] = "-";
  if (started.isValid()) formatReadingStatsShortDate(started, date, sizeof(date));
  const uint32_t left = timeLeft(book);
  const uint32_t seconds = readingSeconds(book);
  // Likely finish: the time left at this book's average reading time per calendar day so far.
  char finish[24] = "-";
  if (left > 0 && seconds > 0 && started.isValid()) {
    const uint32_t first = readingStatsDayIndex(started);
    if (data.calendar.today >= first) {
      const uint64_t days = (uint64_t(left) * (data.calendar.today - first + 1) + seconds - 1) / seconds;
      ReadingStatsDate end;
      if (days < 3650 && readingStatsDateFromDayIndex(data.calendar.today + static_cast<uint32_t>(days), end)) {
        formatReadingStatsShortDate(end, finish, sizeof(finish));
      }
    }
  }
  const int line = c.normal + 4;
  const int progressH = 8 + c.normal + 6 + 18 + 3 * line + 6;
  char percent[8];
  snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(std::max(0.0f, book.percent)));
  int inner = titledCard(c, y, progressH, tr(STR_STATS_PROGRESS_LBL), percent);
  meter(c, c.x + kPad, inner, c.width - 2 * kPad, std::max(0.0f, book.percent));
  inner += 18;
  pair(c, inner, tr(STR_STATS_STARTED), date);
  pair(c, inner + line, tr(STR_INSIGHTS_LIKELY_FINISH), finish);
  pair(c, inner + 2 * line, tr(STR_INSIGHTS_TIME_LEFT), left > 0 ? duration(left) : "-");
  y += progressH + kGap;

  const uint32_t sessions = book.stats.sessionCount;
  const std::string values[] = {duration(seconds), std::to_string(sessions),
                                sessions ? duration(book.stats.totalReadingSeconds / sessions) : "-"};
  const std::string labels[] = {tr(STR_INSIGHTS_TIME_READ), tr(STR_STATS_SESSIONS_LBL), tr(STR_INSIGHTS_PER_SESSION)};
  const int figureH = c.large + c.small + 16;
  figures(c, y, figureH, values, labels, 3);
  y += figureH + kGap;

  uint32_t minutes[7];
  std::string days[7];
  const StrId dayNames[] = {StrId::STR_STATS_MON, StrId::STR_STATS_TUE, StrId::STR_STATS_WED, StrId::STR_STATS_THU,
                            StrId::STR_STATS_FRI, StrId::STR_STATS_SAT, StrId::STR_STATS_SUN};
  for (int i = 0; i < 7; ++i) {
    minutes[i] = (book.daySeconds[i] + 30) / 60;
    ReadingStatsDate day;
    if (readingStatsDateFromDayIndex(data.calendar.today - 6 + i, day)) {
      days[i] = I18N.get(dayNames[readingStatsDayOfWeekIndex(day)]);
    }
  }
  constexpr int barH = 48;
  const int weekH = 8 + c.normal + 6 + barsHeight(c, barH) + 8;
  inner = titledCard(c, y, weekH, tr(STR_INSIGHTS_BOOK_WEEK));
  bars(c, inner, barH, minutes, days, 7);
  y += weekH + kGap;

  const int lastH = 3 * line + 16;
  card(c, y, lastH);
  pair(c, y + 8, tr(STR_INSIGHTS_WORDS_BOOK), std::to_string(book.savedWords));
  pair(c, y + 8 + line, tr(STR_INSIGHTS_HIGHLIGHTS_BOOK), std::to_string(book.highlights));
  std::string speed = "-";
  if (book.charSeconds >= 60) speed = number(static_cast<uint32_t>(uint64_t(book.chars) * 3600 / book.charSeconds));
  pair(c, y + 8 + 2 * line, tr(STR_INSIGHTS_CHARS_HOUR), speed);
}
}  // namespace

void render(GfxRenderer& renderer, const MappedInputManager* mappedInput, const InsightsData& data, const State& state,
            Targets& targets) {
  targets = Targets();
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int hintReserve = UITheme::getButtonHintsReserve(renderer);
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, hintReserve > 0, false);
  const bool open = state.book >= 0 && state.book < static_cast<int>(data.books.size());
  const char* title = open ? tr(STR_INSIGHTS_BOOK_TITLE) : tr(STR_READING_INSIGHTS);
  int y = 0;
  const bool touch = mappedInput && mappedInput->hasTouchHardware();
  if (touch) {
    TouchHeaderBackButton::drawCompact(renderer, title, false, false, TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, 0);
    const Rect header = TouchHeaderBackButton::compactHeaderRect(renderer);
    y = header.y + header.height;
  } else {
    const Rect header = UITheme::getHeaderRect(renderer, CompactHeader::height(metrics), safe);
    CompactHeader::drawTitle(renderer, title, false, &header);
    y = header.y + header.height;
  }
  const Canvas canvas{renderer,
                      safe.x + kMargin,
                      safe.width - 2 * kMargin,
                      renderer.getLineHeight(SMALL_FONT_ID),
                      renderer.getLineHeight(UI_10_FONT_ID),
                      renderer.getLineHeight(UI_12_FONT_ID)};
  const int bottom = safe.y + safe.height - kDotsClearance;

  if (!data.calendar.hasDate) {
    centred(canvas, UI_10_FONT_ID, canvas.x, canvas.width, y + 80, tr(STR_INSIGHTS_NEEDS_CLOCK));
  } else if (open) {
    detail(canvas, y + kGap, data, data.books[state.book]);
  } else {
    const StrId names[] = {StrId::STR_INSIGHTS_OVERVIEW, StrId::STR_INSIGHTS_BOOKS, StrId::STR_INSIGHTS_JAPANESE};
    const int tabW = canvas.width / TAB_COUNT;
    for (int i = 0; i < TAB_COUNT; ++i) {
      const Rect rect{canvas.x + i * tabW, y, tabW, kTabH};
      targets.tabs[i] = rect;
      const char* name = I18N.get(names[i]);
      const bool active = state.tab == i;
      centred(canvas, UI_10_FONT_ID, rect.x, rect.width, rect.y + (kTabH - canvas.normal) / 2 - 2, name, active);
      if (active) {
        const int barW = widthOf(canvas, UI_10_FONT_ID, name, true) + 16;
        renderer.fillRoundedRect(rect.x + (tabW - barW) / 2, rect.y + kTabH - 5, barW, 4, 2, Color::Black);
      }
    }
    renderer.drawLine(canvas.x, y + kTabH, canvas.x + canvas.width, y + kTabH, true);
    y += kTabH + kGap;
    if (state.tab == BOOKS) {
      books(canvas, y, bottom, data, state, targets, ButtonFocus::shown());
    } else if (state.tab == JAPANESE) {
      japanese(canvas, y, data);
    } else {
      overview(canvas, y, bottom, data);
    }
  }

  if (hintReserve > 0 && mappedInput) {
    const auto labels =
        mappedInput->mapLabels(mappedInput->withBackArrow(tr(STR_BACK)),
                               state.tab == BOOKS && !open ? tr(STR_SELECT) : "", tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  }
}
}  // namespace InsightsView
