#pragma once

#include <cstdint>
#include <string>

#include "BookReadingStats.h"
#include "GlobalReadingStats.h"
#include "InsightsData.h"

class GfxRenderer;
class MappedInputManager;

// The inktea Reading Stats: a tabbed screen (Book, Habits, Totals, Library, Japanese) of stacked-figure tiles.
// Drawn only when GUI.hasTabbedStats(); the legacy pages in BookStatsView.cpp are untouched.
namespace InkteaStatsView {
enum Tab : uint8_t { BOOK, HABITS, TOTALS, LIBRARY, JAPANESE, TAB_COUNT };

constexpr int kRowsPerPage = 5;  // books per Library page

// Touch ids (BookStatsTouchTarget uses 1 and 10..24).
constexpr int kTabBase = 30;  // + tab index in the visible tab list
constexpr int kRowBase = 40;  // + row on the Library page
constexpr int kHeaderEdit = 48;
constexpr int kClearStart = 49;
constexpr int kClearFinished = 50;

struct State {
  Tab tab = BOOK;
  int sub = 0;       // page inside the tab
  int detail = -1;   // Library book that is open, or -1
  int selected = 0;  // highlighted Library row on button boards
};

struct Model {
  bool hasBook = false;
  bool hasClock = false;
  bool hasAllDevices = false;
  bool canSync = false;
  bool canEdit = false;
  const std::string* title = nullptr;
  const std::string* syncPath = nullptr;
  const BookReadingStats* stats = nullptr;
  float percent = -1.0f;
  bool hasEstimate = false;
  uint32_t estimateSeconds = 0;
  const GlobalReadingStats* device = nullptr;
  const GlobalReadingStats* all = nullptr;
  const InsightsData* insights = nullptr;
};

// Visible tabs in order; returns how many.
int visibleTabs(const Model& model, Tab* out);
// Pages in the current tab (or in the open book).
int pageCount(const Model& model, const State& state);
void render(GfxRenderer& renderer, const MappedInputManager* mappedInput, const Model& model, const State& state);
void renderEdit(GfxRenderer& renderer, const MappedInputManager* mappedInput, const std::string& title,
                const BookReadingStats& stats, int selectedField);
}  // namespace InkteaStatsView
