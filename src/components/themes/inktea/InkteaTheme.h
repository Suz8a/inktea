#pragma once

#include "components/themes/lyra/LyraTheme.h"

// inktea theme metrics. Stage 0: identical to Lyra; values diverge as stages land.
namespace InkteaMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  return v;
}();
}  // namespace InkteaMetrics

// The inktea UI redesign. It derives from Lyra so that every screen not yet redesigned keeps the Lyra look; only
// this class overrides the redesign hooks declared on BaseTheme.
class InkteaTheme : public LyraTheme {};
