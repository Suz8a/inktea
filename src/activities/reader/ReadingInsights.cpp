#include "ReadingInsights.h"

#include <algorithm>

void buildReadingInsightsFromHistory(const uint32_t anchorDay, const std::array<uint8_t, READING_HISTORY_BYTES>& bits,
                                     const uint16_t storedLongestStreak, const uint32_t today, ReadingInsights& out) {
  ReadingStatsDate todayDate;
  if (!readingStatsDateFromDayIndex(today, todayDate)) return;
  out.hasDate = true;
  out.today = today;

  const auto read = [&](const int64_t day) {
    return day >= 0 && day <= int64_t(today) && readingHistoryHasDay(anchorDay, bits, static_cast<uint32_t>(day));
  };

  for (int i = 0; i < ReadingInsights::RECENT_DAYS; ++i) {
    if (read(int64_t(today) - (ReadingInsights::RECENT_DAYS - 1) + i)) out.dayReadMask |= 1u << i;
  }

  out.dayStreak = computeReadingHistoryCurrentStreak(anchorDay, bits, &todayDate);
  out.bestDayStreak = std::max(storedLongestStreak, computeReadingHistoryLongestStreak(anchorDay, bits));
  out.bestDayStreak = std::max(out.bestDayStreak, out.dayStreak);
  out.hasAnyHistory = out.bestDayStreak > 0;

  const int64_t thisMonday = int64_t(today) - readingStatsDayOfWeekIndex(todayDate);
  const int64_t windowStart = std::max<int64_t>(0, int64_t(anchorDay) - int64_t(READING_HISTORY_DAYS - 1));
  // Scan back to the oldest stored day, even when the last reading was long ago.
  const int historyWeeks = static_cast<int>(std::max<int64_t>(0, thisMonday - windowStart) / 7) + 2;
  uint16_t run = 0;
  bool currentOpen = true;
  for (int week = 0; week < historyWeeks; ++week) {
    bool any = false;
    for (int d = 0; d < 7 && !any; ++d) any = read(thisMonday - int64_t(week) * 7 + d);
    run = any ? run + 1 : 0;
    out.bestWeekStreak = std::max(out.bestWeekStreak, run);
    if (currentOpen) {
      if (any) {
        ++out.weekStreak;
      } else if (week > 0) {  // An unread current week does not end the streak yet
        currentOpen = false;
      }
    }
  }

  uint16_t year = todayDate.year;
  uint8_t month = todayDate.month;
  for (int i = ReadingInsights::MONTHS - 1; i >= 0; --i) {
    const ReadingStatsDate firstDate{year, month, 1};
    if (!firstDate.isValid()) break;
    const int64_t first = readingStatsDayIndex(firstDate);
    const uint8_t length = daysInMonth(year, month);
    out.monthNumber[i] = month;
    out.monthLength[i] = length;
    if (first >= windowStart) {
      out.monthKnownMask |= 1u << i;
      for (uint8_t d = 0; d < length; ++d) out.monthDaysRead[i] += read(first + d) ? 1 : 0;
    }
    if (--month == 0) {
      month = 12;
      --year;
    }
  }

  // Early in 2000 the window would start before day zero; those cells stay unread.
  const int64_t heatFirst = thisMonday - int64_t(ReadingInsights::HEAT_WEEKS - 1) * 7;
  out.heatFirstDay = static_cast<uint32_t>(std::max<int64_t>(0, heatFirst));
  for (int cell = 0; cell < ReadingInsights::HEAT_CELLS; ++cell) {
    const int64_t day = heatFirst + cell;
    if (day > int64_t(today)) break;
    ++out.heatElapsedDays;
    if (!read(day)) continue;
    out.heat[cell / 8] |= 1u << (cell % 8);
    ++out.heatReadDays;
  }
}
