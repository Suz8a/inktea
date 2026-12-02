#pragma once

#include <string>

#include "components/themes/BaseTheme.h"

// What SleepActivity hands to BaseTheme::drawSleepWallpaper. Only the fields the wallpaper kind needs are set.
struct SleepWallpaperContext {
  Rect cover{};                                // Cover: the artwork's rectangle (the wallpaper frames it)
  const RecentBook* book = nullptr;            // Dashboard: title, author, cover path
  const std::string* title = nullptr;          // Stats: heading under "Reading Stats"
  const BookReadingStats* stats = nullptr;     // null when the book has no tracked statistics
  const GlobalReadingStats* global = nullptr;  // Dashboard footer
  float progressPercent = -1.0f;               // < 0 = unknown
  const char* chapterTitle = nullptr;          // Dashboard: shown under the title instead of the author
};
