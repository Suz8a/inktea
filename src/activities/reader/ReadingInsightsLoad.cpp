#include <Logging.h>

#include <iterator>

#include "DailyReadingStats.h"
#include "GlobalReadingStats.h"
#include "ReadingInsights.h"

void loadReadingInsights(const GlobalReadingStats& local, ReadingInsights& out) {
  out = {};
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now)) return;
  const uint32_t today = readingStatsDayIndex(now.date);

  uint32_t anchorDay = 0;
  uint16_t longest = 0;
  std::array<uint8_t, READING_HISTORY_BYTES> bits{};
  local.displayHistory(anchorDay, bits, longest);
  buildReadingInsightsFromHistory(anchorDay, bits, longest, today, out);

  // The 7-day window always falls inside this month and the previous one, which
  // are also the only months a sync is guaranteed to keep.
  const uint32_t thisFirst = today - now.date.day + 1;
  uint32_t current[31];
  uint32_t previous[31]{};
  bool currentStored = false;
  bool previousStored = false;
  const bool hasPrevious = thisFirst > 0;
  if (!DailyReadingStats::monthSeconds(today, current, currentStored) ||
      (hasPrevious && !DailyReadingStats::monthSeconds(thisFirst - 1, previous, previousStored))) {
    LOG_ERR("Insights", "Cannot read daily reading time");
    return;
  }
  out.dailyOk = true;

  uint32_t previousLength = 0;
  if (hasPrevious) {
    ReadingStatsDate last;
    if (readingStatsDateFromDayIndex(thisFirst - 1, last)) previousLength = last.day;
  }
  uint64_t recentTotal = 0;
  for (int i = 0; i < ReadingInsights::RECENT_DAYS; ++i) {
    const int64_t day = int64_t(today) - (ReadingInsights::RECENT_DAYS - 1) + i;
    if (day >= int64_t(thisFirst)) {
      out.daySeconds[i] = current[day - thisFirst];
    } else if (day >= int64_t(thisFirst) - int64_t(previousLength)) {
      out.daySeconds[i] = previous[day - (int64_t(thisFirst) - previousLength)];
    }
    recentTotal += out.daySeconds[i];
  }
  out.sevenDayAverageSeconds = static_cast<uint32_t>(recentTotal / ReadingInsights::RECENT_DAYS);
  for (const uint32_t seconds : current) out.thisMonthSeconds += seconds;
  for (const uint32_t seconds : previous) out.lastMonthSeconds += seconds;
  // A missing file means "nothing read" only if the calendar agrees.
  out.lastMonthKnown = previousStored || out.monthDaysRead[ReadingInsights::MONTHS - 2] == 0;
}
