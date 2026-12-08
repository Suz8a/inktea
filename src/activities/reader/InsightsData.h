#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "BookReadingStats.h"
#include "ReadingInsights.h"
#include "util/ReadingLog.h"

struct GlobalReadingStats;

// Everything the Reading Insights screens show, gathered once when they open.
struct InsightsData {
  static constexpr int WEEKS = 5;
  static constexpr size_t MAX_BOOKS = 40;

  struct BookRow {
    ReadingLog::Book info;
    float percent = -1.0f;
    uint32_t monthSeconds = 0;
    uint32_t yearSeconds = 0;
    uint32_t loggedSeconds = 0;
    uint32_t daySeconds[7]{};  // [6] is today
    uint32_t lastDay = 0;
    uint32_t chars = 0;
    uint32_t charSeconds = 0;
    uint32_t highlights = 0;
    uint16_t savedWords = 0;
    BookReadingStats stats;
  };

  ReadingInsights calendar;
  std::vector<BookRow> books;  // most read this month first
  // Indices into books still being read: not finished, and still on the card at their logged path.
  std::vector<uint8_t> reading;
  uint16_t booksThisMonth = 0;
  // This month's time in Japanese, English, Spanish and other books.
  std::array<uint32_t, 4> languageSeconds{};
  // Last five weeks, oldest first.
  uint32_t weekChars[WEEKS]{};
  uint32_t weekCharSeconds[WEEKS]{};
  uint16_t weekWords[WEEKS]{};
  uint32_t lookups = 0;  // in those weeks
  uint32_t monthHighlights = 0;
  uint16_t totalWords = 0;
  uint16_t wordsNotExported = 0;
};

void loadInsightsData(const GlobalReadingStats& local, InsightsData& out);
