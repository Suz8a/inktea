#include "BookStatsActivity.h"

#include <algorithm>
#include <Memory.h>
#include <I18n.h>

#include "BookStatsView.h"
#include "EpubReaderMenuModel.h"
#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "activities/network/StatsUploadActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "network/ReadingSyncUpload.h"
#include "sync/BookSyncFile.h"
#include "sync/SyncPending.h"
#include "util/InputReleaseGuard.h"

namespace {

void drawPageIndicators(const GfxRenderer& renderer, const int currentPage, const int totalPages) {
  if (totalPages <= 1) {
    return;
  }

  constexpr int kDotSize = 8;
  constexpr int kDotSpacing = 6;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int totalDotWidth = totalPages * kDotSize + (totalPages - 1) * kDotSpacing;
  const int dotsStartX = (renderer.getScreenWidth() - totalDotWidth) / 2;
  const int dotY = renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing - 4;
  for (int pageIndex = 0; pageIndex < totalPages; ++pageIndex) {
    const int dotX = dotsStartX + pageIndex * (kDotSize + kDotSpacing);
    if (pageIndex == currentPage) {
      renderer.fillRect(dotX, dotY, kDotSize, kDotSize, true);
    } else {
      renderer.drawRect(dotX, dotY, kDotSize, kDotSize, true);
    }
  }
}

}  // namespace

BookStatsActivity::BookStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& title,
                                     const std::string& bookCachePath, const BookReadingStats& stats,
                                     const float progressPercent, const bool hasEstimatedTimeLeft,
                                     const uint32_t estimatedTimeLeftSeconds, const GlobalReadingStats& globalStats,
                                     const bool returnToHomeOnExit)
    : Activity("BookStats", renderer, mappedInput),
      bookTitle(title),
      bookCachePath(bookCachePath),
      stats(stats),
      savedCompleted(stats.isCompleted),
      globalStats(globalStats),
      returnToHomeOnExit(returnToHomeOnExit),
      progressPercent(progressPercent),
      hasEstimatedTimeLeft(hasEstimatedTimeLeft),
      estimatedTimeLeftSeconds(estimatedTimeLeftSeconds) {}

BookStatsActivity::BookStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& title,
                                     const std::string& bookCachePath, const BookReadingStats& stats,
                                     const float progressPercent, const bool hasEstimatedTimeLeft,
                                     const uint32_t estimatedTimeLeftSeconds, const GlobalReadingStats& globalStats,
                                     const GlobalReadingStats& allDevicesStats, const bool returnToHomeOnExit)
    : Activity("BookStats", renderer, mappedInput),
      bookTitle(title),
      bookCachePath(bookCachePath),
      stats(stats),
      savedCompleted(stats.isCompleted),
      globalStats(globalStats),
      allDevicesStats(allDevicesStats),
      showAllDevicesStats(true),
      returnToHomeOnExit(returnToHomeOnExit),
      progressPercent(progressPercent),
      hasEstimatedTimeLeft(hasEstimatedTimeLeft),
      estimatedTimeLeftSeconds(estimatedTimeLeftSeconds) {}

void BookStatsActivity::refreshAllDevicesStats() {
  if (showAllDevicesStats) {
    allDevicesStats = GlobalReadingStats::loadAggregated(globalStats);
  }
}

void BookStatsActivity::loadDailySummary() {
  dailySummary = {};
  if (!halClock.isAvailable()) {
    return;
  }
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now)) {
    LOG_DBG("BookStats", "No local date for daily reading time");
    return;
  }

  dailySummary = DailyReadingStats::summarize(readingStatsDayIndex(now.date));
}

void BookStatsActivity::saveStats() {
  if (!didChangeStats || !hasEditableBook()) {
    return;
  }

  if (!stats.save(bookCachePath)) {
    LOG_ERR("BookStats", "Could not save book stats");
    return;
  }
  globalStats.save();
  if (!syncBookPath.empty()) {
    SyncPending::mark(syncBookPath, SyncPending::STATS_BIT);
    // The date editor can mark the book finished (or not) too.
    if (stats.isCompleted != savedCompleted) BookSyncFile::onFinishedChanged(syncBookPath, stats.isCompleted);
  }
  savedCompleted = stats.isCompleted;
  refreshAllDevicesStats();
  didChangeStats = false;
}

void BookStatsActivity::beginDateEditing() {
  dateEditStatsSnapshot = stats;
  dateEditGlobalStatsSnapshot = globalStats;
  didChangeStatsBeforeDateEdit = didChangeStats;
  dateEditSnapshotValid = true;
  page = Page::EditDates;
  requestUpdate();
}

void BookStatsActivity::finishDateEditing(const bool saveChanges) {
  if (saveChanges) {
    saveStats();
  } else if (dateEditSnapshotValid) {
    stats = dateEditStatsSnapshot;
    globalStats = dateEditGlobalStatsSnapshot;
    didChangeStats = didChangeStatsBeforeDateEdit;
    setResult(ReadingStatsResult{didChangeStats});
  }

  dateEditSnapshotValid = false;
  page = Page::PerBook;
  requestUpdate();
}

void BookStatsActivity::cycleEditField() { selectedEditField = (selectedEditField + 1) % 6; }

ReadingStatsDate BookStatsActivity::defaultDateForField(const bool finishedField) const {
  if (finishedField && stats.finishedDate.isValid()) {
    return stats.finishedDate;
  }
  if (!finishedField && stats.startDate.isValid()) {
    return stats.startDate;
  }
  if (finishedField && stats.startDate.isValid()) {
    return stats.startDate;
  }
  if (!finishedField && stats.finishedDate.isValid()) {
    return stats.finishedDate;
  }

  ReadingStatsDateTime now;
  if (getCurrentLocalReadingStatsDateTime(now)) {
    return now.date;
  }
  return {2000, 1, 1};
}

void BookStatsActivity::applyCompletedState(const bool completed) {
  if (stats.isCompleted == completed) {
    return;
  }

  stats.isCompleted = completed;
  if (completed) {
    globalStats.completedBooks++;
    stats.ensureFinishedDate();
  } else if (globalStats.completedBooks > 0) {
    globalStats.completedBooks--;
  }
}

void BookStatsActivity::normalizeEditedDates(const bool editedFinishedField) {
  if (!stats.startDate.isValid() || !stats.finishedDate.isValid()) {
    return;
  }
  if (compareReadingStatsDate(stats.finishedDate, stats.startDate) >= 0) {
    return;
  }

  if (editedFinishedField) {
    stats.startDate = stats.finishedDate;
  } else {
    stats.finishedDate = stats.startDate;
  }
}

void BookStatsActivity::clearEditedDate(const bool finishedField) {
  ReadingStatsDate& date = finishedField ? stats.finishedDate : stats.startDate;
  date.clear();

  if (finishedField) {
    stats.finishedDateManual = false;
    applyCompletedState(false);
  } else {
    stats.startDateManual = false;
  }

  didChangeStats = true;
  setResult(ReadingStatsResult{true});
  requestUpdate();
}

bool BookStatsActivity::shouldClearDateOnAdjust(const ReadingStatsDate& date, const bool finishedField,
                                                const int fieldIndex, const int delta) {
  if (!date.isValid()) {
    return false;
  }

  switch (fieldIndex) {
    case 0:
      return (date.month == 1 && delta < 0) || (date.month == 12 && delta > 0);
    case 1: {
      const uint8_t monthDays = daysInMonth(date.year, date.month);
      return (date.day == 1 && delta < 0) || (date.day == monthDays && delta > 0);
    }
    case 2:
      return (date.year == 2000 && delta < 0) || (date.year == 2099 && delta > 0);
    default:
      return false;
  }
}

void BookStatsActivity::adjustSelectedDateField(const int delta) {
  const bool finishedField = selectedEditField >= 3;
  ReadingStatsDate& date = finishedField ? stats.finishedDate : stats.startDate;
  const int fieldIndex = selectedEditField % 3;

  if (shouldClearDateOnAdjust(date, finishedField, fieldIndex, delta)) {
    clearEditedDate(finishedField);
    return;
  }

  if (!date.isValid()) {
    date = defaultDateForField(finishedField);
  }

  switch (fieldIndex) {
    case 0: {
      int month = static_cast<int>(date.month) + delta;
      while (month < 1) {
        month += 12;
      }
      while (month > 12) {
        month -= 12;
      }
      date.month = static_cast<uint8_t>(month);
      break;
    }
    case 1: {
      const int monthDays = daysInMonth(date.year, date.month);
      int day = static_cast<int>(date.day) + delta;
      while (day < 1) {
        day += monthDays;
      }
      while (day > monthDays) {
        day -= monthDays;
      }
      date.day = static_cast<uint8_t>(day);
      break;
    }
    case 2: {
      int year = static_cast<int>(date.year) + delta;
      if (year < 2000) {
        year = 2099;
      } else if (year > 2099) {
        year = 2000;
      }
      date.year = static_cast<uint16_t>(year);
      break;
    }
  }

  const uint8_t monthDays = daysInMonth(date.year, date.month);
  if (date.day > monthDays) {
    date.day = monthDays;
  }

  if (finishedField) {
    stats.finishedDateManual = true;
    applyCompletedState(true);
  } else {
    stats.startDateManual = true;
  }
  normalizeEditedDates(finishedField);

  didChangeStats = true;
  setResult(ReadingStatsResult{true});
  requestUpdate();
}

void BookStatsActivity::onEnter() {
  Activity::onEnter();
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);
  }
  ignoreInitialBackRelease = mappedInput.isPressed(MappedInputManager::Button::Back);
  ignoreInitialConfirmRelease = mappedInput.isPressed(MappedInputManager::Button::Confirm);
  ignoreInitialPowerRelease = mappedInput.isPressed(MappedInputManager::Button::Power);
  if (bookCachePath.empty()) page = Page::ThisDevice;
  if (GUI.hasTabbedStats()) {
    // Book is the first tab while a book is open; with none the stats open on Totals.
    inkState.tab = bookCachePath.empty() ? InkteaStatsView::TOTALS : InkteaStatsView::BOOK;
    if (halClock.isAvailable()) loadInsights();
  }
  loadDailySummary();
  previousOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  requestUpdate();
}

void BookStatsActivity::onExit() {
  saveStats();
  renderer.setOrientation(previousOrientation);
  Activity::onExit();
}

void BookStatsActivity::exitStatsActivity() {
  if (returnToHomeOnExit) {
    onGoHome();
    return;
  }

  finish();
}

bool BookStatsActivity::showNextStatsPage() {
  switch (page) {
    case Page::PerBook:
      page = Page::ThisDevice;
      break;
    case Page::ThisDevice:
      page = showAllDevicesStats ? Page::AllDevices : Page::Insights;
      break;
    case Page::AllDevices:
      page = Page::Insights;
      break;
    default:
      return false;
  }
  if (page == Page::Insights) loadInsights();
  requestUpdate();
  return true;
}

bool BookStatsActivity::showPreviousStatsPage() {
  switch (page) {
    case Page::Insights:
      page = showAllDevicesStats ? Page::AllDevices : Page::ThisDevice;
      break;
    case Page::AllDevices:
      page = Page::ThisDevice;
      break;
    case Page::ThisDevice:
      page = Page::PerBook;
      break;
    default:
      return false;
  }
  requestUpdate();
  return true;
}

int BookStatsActivity::pageIndex() const {
  if (page == Page::Insights) return pageCount() - 1;
  return static_cast<int>(page);
}

void BookStatsActivity::loadInsights() {
  insightsState = {};
  if (insights) return;
  insights = makeUniqueNoThrow<InsightsData>();
  if (!insights) {
    LOG_ERR("Insights", "OOM: insights data");
    page = showAllDevicesStats ? Page::AllDevices : Page::ThisDevice;
    return;
  }
  RenderLock lock(*this);
  // The first visit reads each recent book's metadata, which takes a moment.
  GUI.drawPopup(renderer, tr(STR_LOADING));
  loadInsightsData(globalStats, *insights);
}

void BookStatsActivity::handleInsightsInput() {
  const int books = insights ? static_cast<int>(insights->books.size()) : 0;
  const auto show = [this]() { requestUpdate(); };
  const auto back = [this, &show]() {
    if (insightsState.book >= 0) {
      insightsState.book = -1;
      show();
    } else if (insightsState.tab > 0) {
      --insightsState.tab;
      show();
    } else {
      showPreviousStatsPage();
    }
  };
  if (TouchHeaderBackButton::wasTapped(mappedInput, TouchHeaderBackButton::compactHeaderRect(renderer))) {
    if (insightsState.book >= 0) {
      back();
    } else {
      exitStatsActivity();
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) &&
      mappedInput.wasSwipe() == MappedInputManager::SwipeDir::None) {
    mappedInput.suppressNextBackRelease();
    if (insightsState.book >= 0) {
      back();
    } else {
      exitStatsActivity();
    }
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Right) {
    mappedInput.suppressNextBackRelease();
    back();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Left) {
    if (insightsState.book < 0 && insightsState.tab + 1 < InsightsView::TAB_COUNT) {
      ++insightsState.tab;
      show();
    }
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (insightsState.book >= 0) return;
    const auto hits = [x, y](const Rect& r) {
      return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
    };
    for (int i = 0; i < InsightsView::TAB_COUNT; ++i) {
      if (!hits(insightsTargets.tabs[i])) continue;
      insightsState.tab = i;
      show();
      return;
    }
    for (int i = 0; i < insightsTargets.rowCount && i < books; ++i) {
      if (insightsState.tab != InsightsView::BOOKS || !hits(insightsTargets.rows[i])) continue;
      insightsState.book = insightsState.selected = i;
      show();
      return;
    }
    return;
  }
  const bool list = insightsState.book < 0 && insightsState.tab == InsightsView::BOOKS && insightsTargets.rowCount > 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    mappedInput.suppressNextConfirmRelease();
    if (list) {
      insightsState.book = std::min(insightsState.selected, insightsTargets.rowCount - 1);
      show();
    }
    return;
  }
  // Left and Right move between tabs; Up and Down choose a book.
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    back();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    if (insightsState.book < 0 && insightsState.tab + 1 < InsightsView::TAB_COUNT) {
      ++insightsState.tab;
      show();
    }
  } else if (list && mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    insightsState.selected = (insightsState.selected + 1) % insightsTargets.rowCount;
    show();
  } else if (list && mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    insightsState.selected = (insightsState.selected + insightsTargets.rowCount - 1) % insightsTargets.rowCount;
    show();
  }
}

bool BookStatsActivity::selectEditFieldFromTouchTarget(const int touchTarget) {
  if (touchTarget < BookStatsTouchTarget::DateFieldBase ||
      touchTarget >= BookStatsTouchTarget::DateFieldBase + BookStatsTouchTarget::DateFieldCount) {
    return false;
  }

  const int newEditField = touchTarget - BookStatsTouchTarget::DateFieldBase;
  if (selectedEditField != newEditField) {
    selectedEditField = newEditField;
    requestUpdate();
  }
  return true;
}

bool BookStatsActivity::canSyncReadingStats() const { return ReadingSyncUpload::canSyncReadingStats(); }

void BookStatsActivity::startSyncReadingStats() {
  // Ask here so Cancel returns to these stats instead of an already-closed reader.
  auto confirm = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_SYNC_READING_STATS),
                                                         tr(STR_SYNC_READING_STATS_CONFIRM), true);
  if (!confirm) {
    LOG_ERR("BookStats", "Cannot allocate Sync Reading Stats confirmation");
    return;
  }
  startActivityForResult(std::move(confirm), [this](const ActivityResult& result) {
    if (result.isCancelled) {
      requestUpdate();
      return;
    }
    auto sync = makeUniqueNoThrow<StatsUploadActivity>(renderer, mappedInput, std::string{},
                                                       StatsUploadActivity::Scope::ReadingStats, true);
    if (!sync) {
      LOG_ERR("BookStats", "Cannot allocate Sync Reading Stats activity");
      requestUpdate();
      return;
    }
    // Only a reader underneath is a screen to come back to; Home is the default anyway.
    if (activityManager.isReaderActivity())
      sync->setReturnToBook(activityManager.getCurrentBookPath(),
                            static_cast<uint8_t>(EpubReaderMenuAction::READING_STATS));
    saveStats();
    // Close normally first: the parent (often the reader) imports these stats
    // edits in its result handler before the sync replaces the stack.
    activityManager.replaceAfterReturn(std::move(sync));
    finish();
  });
}

InkteaStatsView::Model BookStatsActivity::inkteaModel() const {
  InkteaStatsView::Model model;
  model.hasBook = !bookCachePath.empty();
  model.hasClock = halClock.isAvailable();
  model.hasAllDevices = showAllDevicesStats;
  model.canSync = canSyncReadingStats();
  model.canEdit = hasEditableBook();
  model.title = &bookTitle;
  model.syncPath = &syncBookPath;
  model.stats = &stats;
  model.percent = progressPercent;
  model.hasEstimate = hasEstimatedTimeLeft;
  model.estimateSeconds = estimatedTimeLeftSeconds;
  model.device = &globalStats;
  model.all = &allDevicesStats;
  model.insights = insights.get();
  return model;
}

void BookStatsActivity::handleInkteaInput() {
  using namespace InkteaStatsView;
  const Model model = inkteaModel();
  Tab tabs[TAB_COUNT];
  const int tabCount = visibleTabs(model, tabs);
  int index = 0;
  for (int i = 0; i < tabCount; ++i) {
    if (tabs[i] == inkState.tab) index = i;
  }
  inkState.tab = tabs[index];
  const int pages = InkteaStatsView::pageCount(model, inkState);
  const auto goTab = [&](const int i, const bool last) {
    inkState.tab = tabs[i];
    inkState.sub = last ? InkteaStatsView::pageCount(model, inkState) - 1 : 0;
    inkState.selected = 0;
    requestUpdate();
  };
  const auto next = [&]() {
    if (inkState.sub + 1 < pages) {
      ++inkState.sub;
      inkState.selected = 0;
      requestUpdate();
    } else if (inkState.detail < 0 && index + 1 < tabCount) {
      goTab(index + 1, false);
    }
  };
  const auto previous = [&]() {
    if (inkState.sub > 0) {
      --inkState.sub;
      inkState.selected = 0;
      requestUpdate();
      return true;
    }
    if (inkState.detail < 0 && index > 0) {
      goTab(index - 1, true);
      return true;
    }
    return false;
  };
  const auto back = [&]() {
    if (inkState.detail >= 0) {
      // detail is an index into books; return to its row in the reading list.
      int position = 0;
      if (insights) {
        const auto found = std::find(insights->reading.begin(), insights->reading.end(), inkState.detail);
        if (found != insights->reading.end()) position = static_cast<int>(found - insights->reading.begin());
      }
      inkState.sub = position / kRowsPerPage;
      inkState.selected = position % kRowsPerPage;
      inkState.detail = -1;
      requestUpdate();
    } else {
      exitStatsActivity();
    }
  };
  const bool bookList = inkState.detail < 0 && inkState.tab == LIBRARY && insights && !insights->books.empty() &&
                        inkState.sub < pages - 1;
  const auto openRow = [&](const int row) {
    const int position = inkState.sub * kRowsPerPage + row;
    if (!insights || position >= static_cast<int>(insights->reading.size())) return;
    inkState.detail = insights->reading[position];
    inkState.sub = 0;
    requestUpdate();
  };

  if (TouchHeaderBackButton::wasTapped(mappedInput, TouchHeaderBackButton::compactHeaderRect(renderer))) {
    back();
    return;
  }
  int target = -1;
  if (mappedInput.wasItemTapped(target)) {
    if (target == BookStatsTouchTarget::SyncAll && canSyncReadingStats()) {
      startSyncReadingStats();
    } else if ((target == kHeaderEdit || target == BookStatsTouchTarget::StartedDaysStat) && hasEditableBook() &&
               inkState.tab == BOOK && inkState.detail < 0) {
      beginDateEditing();
    } else if (target >= kTabBase && target < kTabBase + tabCount && inkState.detail < 0) {
      goTab(target - kTabBase, false);
    } else if (target >= kRowBase && target < kRowBase + kRowsPerPage && bookList) {
      openRow(target - kRowBase);
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) &&
      mappedInput.wasSwipe() == MappedInputManager::SwipeDir::None) {
    mappedInput.suppressNextBackRelease();
    back();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    mappedInput.suppressNextConfirmRelease();
    if (bookList) {
      openRow(inkState.selected);
    } else if (inkState.tab == BOOK && inkState.detail < 0 && hasEditableBook()) {
      beginDateEditing();
    } else if (inkState.tab == TOTALS && canSyncReadingStats()) {
      startSyncReadingStats();
    } else {
      exitStatsActivity();
    }
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    next();
  } else if (swipe == MappedInputManager::SwipeDir::Right) {
    if (!previous()) back();
  } else if (bookList && mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    const int rows = std::min(kRowsPerPage, static_cast<int>(insights->reading.size()) - inkState.sub * kRowsPerPage);
    inkState.selected = (inkState.selected + 1) % std::max(1, rows);
    requestUpdate();
  } else if (bookList && mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    const int rows = std::min(kRowsPerPage, static_cast<int>(insights->reading.size()) - inkState.sub * kRowsPerPage);
    inkState.selected = (inkState.selected + std::max(1, rows) - 1) % std::max(1, rows);
    requestUpdate();
  } else if (mappedInput.wasPressed(MappedInputManager::Button::Right) ||
             mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    next();
  } else if (mappedInput.wasPressed(MappedInputManager::Button::Left) ||
             mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    previous();
  }
}

void BookStatsActivity::loop() {
  if (InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Back,
                                               ignoreInitialBackRelease) ||
      InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Power,
                                               ignoreInitialPowerRelease) ||
      InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Confirm,
                                               ignoreInitialConfirmRelease)) {
    return;
  }

  if (GUI.hasTabbedStats() && page != Page::EditDates) {
    handleInkteaInput();
    return;
  }

  if (page == Page::Insights) {
    handleInsightsInput();
    return;
  }

  if (TouchHeaderBackButton::wasTapped(mappedInput, TouchHeaderBackButton::compactHeaderRect(renderer))) {
    if (page == Page::EditDates) {
      finishDateEditing(true);
    } else {
      exitStatsActivity();
    }
    return;
  }
  int syncTarget = -1;
  const bool syncPage = usesNoRtcSingleScreenLayout() || page == Page::ThisDevice;
  if (syncPage && canSyncReadingStats() && mappedInput.wasItemTapped(syncTarget) &&
      syncTarget == BookStatsTouchTarget::SyncAll) {
    startSyncReadingStats();
    return;
  }

  if (usesNoRtcSingleScreenLayout()) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      mappedInput.suppressNextBackRelease();
      exitStatsActivity();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      mappedInput.suppressNextConfirmRelease();
      if (canSyncReadingStats()) {
        startSyncReadingStats();
        return;
      }
      exitStatsActivity();
      return;
    }
    return;
  }

  const bool upOrLeftPressed = mappedInput.wasPressed(MappedInputManager::Button::Up) ||
                               mappedInput.wasPressed(MappedInputManager::Button::Left);
  const bool downOrRightPressed = mappedInput.wasPressed(MappedInputManager::Button::Down) ||
                                  mappedInput.wasPressed(MappedInputManager::Button::Right);

  if (page == Page::EditDates) {
    int touchedTarget = -1;
    if (mappedInput.wasItemTouchedDown(touchedTarget) && selectEditFieldFromTouchTarget(touchedTarget)) {
      return;
    }
    int tappedTarget = -1;
    if (mappedInput.wasItemTapped(tappedTarget)) {
      if (selectEditFieldFromTouchTarget(tappedTarget)) {
        return;
      }
      if (tappedTarget == BookStatsTouchTarget::DateAdjustUp) {
        adjustSelectedDateField(1);
        return;
      }
      if (tappedTarget == BookStatsTouchTarget::DateAdjustDown) {
        adjustSelectedDateField(-1);
        return;
      }
      if (tappedTarget == InkteaStatsView::kClearStart || tappedTarget == InkteaStatsView::kClearFinished) {
        clearEditedDate(tappedTarget == InkteaStatsView::kClearFinished);
        return;
      }
      if (tappedTarget == BookStatsTouchTarget::DateSave) {
        finishDateEditing(true);
        return;
      }
      if (tappedTarget == BookStatsTouchTarget::DateCancel) {
        finishDateEditing(false);
        return;
      }
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      finishDateEditing(true);
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      cycleEditField();
      requestUpdate();
      return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Up) ||
        mappedInput.wasPressed(MappedInputManager::Button::Left)) {
      adjustSelectedDateField(-1);
      return;
    }
    if (mappedInput.wasPressed(MappedInputManager::Button::Down) ||
        mappedInput.wasPressed(MappedInputManager::Button::Right)) {
      adjustSelectedDateField(1);
      return;
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    mappedInput.suppressNextBackRelease();
    exitStatsActivity();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    mappedInput.suppressNextConfirmRelease();
    if (page == Page::PerBook && hasEditableBook()) {
      beginDateEditing();
      return;
    }
    if (page == Page::ThisDevice && canSyncReadingStats()) {
      startSyncReadingStats();
      return;
    }
    exitStatsActivity();
    return;
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left && showNextStatsPage()) {
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right) {
    if (!showPreviousStatsPage()) {
      exitStatsActivity();
    }
    return;
  }

  if (page == Page::PerBook) {
    int touchedTarget = -1;
    if (hasEditableBook() && mappedInput.wasItemTapped(touchedTarget) &&
        touchedTarget == BookStatsTouchTarget::StartedDaysStat) {
      beginDateEditing();
      return;
    }
    if (hasEditableBook() && upOrLeftPressed) {
      beginDateEditing();
      return;
    }
    if (downOrRightPressed) {
      showNextStatsPage();
      return;
    }
    return;
  }

  if (upOrLeftPressed) {
    showPreviousStatsPage();
    return;
  }

  if (downOrRightPressed) {
    showNextStatsPage();
  }
}

void BookStatsActivity::render(RenderLock&&) {
  if (GUI.hasTabbedStats()) {
    if (page == Page::EditDates) {
      InkteaStatsView::renderEdit(renderer, &mappedInput, bookTitle, stats, selectedEditField);
    } else {
      InkteaStatsView::render(renderer, &mappedInput, inkteaModel(), inkState);
    }
    renderer.displayBuffer();
    return;
  }
  if (usesNoRtcSingleScreenLayout()) {
    renderNoRtcCombinedStatsPage(renderer, &mappedInput, bookTitle, stats, progressPercent, hasEstimatedTimeLeft,
                                 estimatedTimeLeftSeconds, globalStats,
                                 showAllDevicesStats ? &allDevicesStats : nullptr, true, canSyncReadingStats());
    renderer.displayBuffer();
    return;
  }

  switch (page) {
    case Page::PerBook:
      renderPerBookStatsPage(renderer, &mappedInput, bookTitle, stats, progressPercent, hasEstimatedTimeLeft,
                             estimatedTimeLeftSeconds, true, hasEditableBook(), true);
      break;
    case Page::ThisDevice:
      renderGlobalStatsPage(renderer, &mappedInput, tr(STR_STATS_THIS_DEVICE_SCREEN), globalStats, true, true,
                            &dailySummary, canSyncReadingStats());
      break;
    case Page::AllDevices:
      renderGlobalStatsPage(renderer, &mappedInput, tr(STR_STATS_ALL_DEVICES_SCREEN), allDevicesStats, true, true);
      break;
    case Page::Insights:
      if (insights) InsightsView::render(renderer, &mappedInput, *insights, insightsState, insightsTargets);
      break;
    case Page::EditDates:
      renderEditBookDatesPage(renderer, &mappedInput, bookTitle, stats, selectedEditField, true);
      break;
  }
  if (page != Page::EditDates && !(page == Page::Insights && insightsState.book >= 0)) {
    drawPageIndicators(renderer, pageIndex(), pageCount());
  }
  renderer.displayBuffer();
}
