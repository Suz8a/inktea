#pragma once

#include <HalGPIO.h>

#include "components/UITheme.h"

// inktea on a touch device: the 3 px focus frame belongs to button navigation only. Touch starts (and returns to) the
// "touch" input mode, in which rows, cards and buttons keep their resting frame and nothing looks selected; the first
// physical button press switches the focus frame back on. Other themes and button-only devices always show focus.
namespace ButtonFocus {
inline bool& touchWasLast() {
  static bool touch = true;
  return touch;
}
inline void noteButton() { touchWasLast() = false; }
inline void noteTouch() { touchWasLast() = true; }
inline bool shown() { return !(UITheme::isInktea() && gpio.hasTouch() && touchWasLast()); }
}  // namespace ButtonFocus
