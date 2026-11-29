#pragma once
#include <array>
#include <cstdint>

#include "ReadingStatsUtils.h"

struct GlobalReadingStats;

// Snapshot behind the Reading Insights stats page. Built once when the screen
// opens; rendering never reads the SD card.
struct ReadingInsights {
  static constexpr int RECENT_DAYS = 7;
  static constexpr int MONTHS = 12;
  static constexpr int HEAT_WEEKS = 26;
  static constexpr int HEAT_CELLS = HEAT_WEEKS * 7;

  bool hasDate = false;         // The clock gave a valid local date
  bool dailyOk = false;         // Daily time counters could be read
  bool lastMonthKnown = false;  // Last month's time is complete enough to show
  bool hasAnyHistory = false;
  uint32_t today = 0;  // readingStatsDayIndex

  uint32_t daySeconds[RECENT_DAYS]{};  // This device; [6] is today
  uint8_t dayReadMask = 0;             // Bit i: the calendar marks recent day i (any device)
  uint32_t sevenDayAverageSeconds = 0;
  uint32_t thisMonthSeconds = 0;
  uint32_t lastMonthSeconds = 0;

  uint16_t dayStreak = 0;
  uint16_t bestDayStreak = 0;
  uint16_t weekStreak = 0;  // Weeks run Monday to Sunday
  uint16_t bestWeekStreak = 0;

  // Oldest first; [11] is the current month.
  uint8_t monthNumber[MONTHS]{};
  uint8_t monthDaysRead[MONTHS]{};
  uint8_t monthLength[MONTHS]{};
  uint16_t monthKnownMask = 0;  // Month starts inside the stored history window

  // Column-major weeks, Monday first; the last column is the current week.
  std::array<uint8_t, (HEAT_CELLS + 7) / 8> heat{};
  uint16_t heatElapsedDays = 0;  // Cells up to and including today
  uint16_t heatReadDays = 0;
  uint32_t heatFirstDay = 0;

  bool heatRead(const int cell) const { return (heat[cell / 8] & (1u << (cell % 8))) != 0; }
};

// Calendar-derived values only (streaks, months, heatmap). No storage access.
void buildReadingInsightsFromHistory(uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                                     uint16_t storedLongestStreak, uint32_t today, ReadingInsights& out);

// Reads the clock, the reading calendar and this and last month's daily counters.
void loadReadingInsights(const GlobalReadingStats& local, ReadingInsights& out);
