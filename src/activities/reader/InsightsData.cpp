#include "InsightsData.h"

#include <Epub.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>

#include "GlobalReadingStats.h"
#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "util/JapaneseStudyWords.h"

namespace {
int languageSlot(const std::string& language) {
  std::string code = language.substr(0, 2);
  for (char& c : code) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
  if (code == "ja" || code == "jp") return 0;
  if (code == "en") return 1;
  if (code == "es" || code == "sp") return 2;
  return 3;
}

struct Gather {
  InsightsData& out;
  uint32_t today = 0;
  uint32_t monthFirst = 0;
  uint32_t yearFirst = 0;
};

InsightsData::BookRow* find(InsightsData& data, const uint32_t key) {
  for (auto& row : data.books)
    if (row.info.key == key) return &row;
  return nullptr;
}
}  // namespace

void loadInsightsData(const GlobalReadingStats& local, InsightsData& out) {
  out = {};
  loadReadingInsights(local, out.calendar);
  if (!out.calendar.hasDate) return;
  if (ReadingLog::needsImport() && !ReadingLog::importHistory()) LOG_ERR("Insights", "History import incomplete");

  Gather gather{out, out.calendar.today};
  ReadingStatsDate date;
  if (!readingStatsDateFromDayIndex(gather.today, date)) return;
  gather.monthFirst = gather.today - date.day + 1;
  gather.yearFirst = readingStatsDayIndex(ReadingStatsDate{date.year, 1, 1});

  out.books.reserve(InsightsData::MAX_BOOKS);
  ReadingLog::forEachBook(
      [](void* context, const ReadingLog::Book& book) {
        auto& data = static_cast<Gather*>(context)->out;
        if (find(data, book.key) || data.books.size() >= InsightsData::MAX_BOOKS) return;
        data.books.emplace_back();
        data.books.back().info = book;
      },
      &gather);
  ReadingLog::forEachDay(
      [](void* context, const ReadingLog::Day& d) {
        auto& g = *static_cast<Gather*>(context);
        if (d.day > g.today) return;
        InsightsData::BookRow* row = find(g.out, d.book);
        const uint32_t age = g.today - d.day;
        if (age < InsightsData::WEEKS * 7) {
          const int week = InsightsData::WEEKS - 1 - static_cast<int>(age / 7);
          g.out.weekChars[week] += d.chars;
          g.out.weekCharSeconds[week] += d.charSeconds;
          g.out.lookups += d.lookups;
        }
        if (d.day >= g.monthFirst) {
          g.out.monthHighlights += d.highlights;
          g.out.languageSeconds[row ? languageSlot(row->info.language) : 3] += d.seconds;
        }
        if (!row) return;
        if (d.day >= g.monthFirst) row->monthSeconds += d.seconds;
        if (d.day >= g.yearFirst) row->yearSeconds += d.seconds;
        if (age < 7) row->daySeconds[6 - age] += d.seconds;
        row->loggedSeconds += d.seconds;
        row->chars += d.chars;
        row->charSeconds += d.charSeconds;
        row->highlights += d.highlights;
        if (d.seconds > 0) row->lastDay = std::max(row->lastDay, d.day);
      },
      &gather);

  // Study words carry the time they were saved and their book's title.
  const uint32_t exported = JapaneseStudyWords::lastExportTime();
  struct Words {
    Gather* gather;
    uint32_t exported;
  } words{&gather, exported};
  JapaneseStudyWords::forEach(
      [](void* context, const JapaneseStudyWord& word) {
        auto& w = *static_cast<Words*>(context);
        InsightsData& data = w.gather->out;
        ++data.totalWords;
        if (word.time > w.exported) ++data.wordsNotExported;
        const uint32_t savedDay = word.time > 946684800U ? (word.time - 946684800U) / 86400 : 0;
        if (savedDay <= w.gather->today && w.gather->today - savedDay < InsightsData::WEEKS * 7) {
          ++data.weekWords[InsightsData::WEEKS - 1 - (w.gather->today - savedDay) / 7];
        }
        for (auto& row : data.books) {
          if (row.info.title == word.book) ++row.savedWords;
        }
      },
      &words);

  std::sort(out.books.begin(), out.books.end(), [](const InsightsData::BookRow& a, const InsightsData::BookRow& b) {
    if (a.monthSeconds != b.monthSeconds) return a.monthSeconds > b.monthSeconds;
    return a.lastDay > b.lastDay;
  });
  for (auto& row : out.books) {
    if (row.monthSeconds > 0) ++out.booksThisMonth;
    const std::string cachePath = Epub::resolveCachePathForFilePath(row.info.path, "/.crosspoint");
    row.stats = BookReadingStats::load(cachePath);
    row.percent = RecentBookProgress::loadCachedEpubPercent(RecentBook{row.info.path});
  }
  static_assert(InsightsData::MAX_BOOKS <= UINT8_MAX, "reading holds uint8_t indices");
  out.reading.clear();
  out.reading.reserve(out.books.size());
  for (size_t i = 0; i < out.books.size(); ++i) {
    const auto& row = out.books[i];
    // A moved or deleted book (including one moved to /Read/) is no longer being read.
    if (row.stats.isCompleted || row.percent >= 99.0f || !Storage.exists(row.info.path.c_str())) continue;
    out.reading.push_back(static_cast<uint8_t>(i));
  }
}
