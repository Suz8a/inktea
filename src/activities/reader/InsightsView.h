#pragma once

#include "InsightsData.h"
#include "components/themes/BaseTheme.h"

class GfxRenderer;
class MappedInputManager;

// The Reading Insights screens: Overview, Books and Japanese tabs, and one book's detail.
// Drawn for e-ink: rounded outlines and light gray fills, no large black areas.
namespace InsightsView {
enum Tab : int { OVERVIEW = 0, BOOKS, JAPANESE, TAB_COUNT };
constexpr int MAX_ROWS = 5;

struct State {
  int tab = OVERVIEW;
  int book = -1;     // the open book, or -1
  int selected = 0;  // the highlighted book row on button boards
};

// Where the touch targets were drawn.
struct Targets {
  Rect tabs[TAB_COUNT];
  Rect rows[MAX_ROWS];
  int rowCount = 0;  // rows show books 0..rowCount-1
};

void render(GfxRenderer& renderer, const MappedInputManager* mappedInput, const InsightsData& data, const State& state,
            Targets& targets);
}  // namespace InsightsView
