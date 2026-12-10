#include "StatusBarIconPickerActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "MappedInputManager.h"
#include "components/ButtonFocus.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#include "util/StatusBarIcons.h"

void StatusBarIconPickerActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  requestUpdate();
}

Rect StatusBarIconPickerActivity::headerRect() const {
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  return TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
}

Rect StatusBarIconPickerActivity::cellRect(const int index) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect header = headerRect();
  constexpr int gap = 10;
  const int pad = metrics.contentSidePadding;
  const int width = (renderer.getScreenWidth() - 2 * pad - gap * (COLUMNS - 1)) / COLUMNS;
  const int height = renderer.getLineHeight(UI_10_FONT_ID) + 56;
  const int top = header.y + header.height + metrics.verticalSpacing;
  return Rect{pad + (index % COLUMNS) * (width + gap), top + (index / COLUMNS) * (height + gap), width, height};
}

void StatusBarIconPickerActivity::choose(const int index) {
  setResult(OptionSelectionResult{static_cast<uint8_t>(index)});
  finish();
}

void StatusBarIconPickerActivity::cancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void StatusBarIconPickerActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, headerRect()) ||
      mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    cancel();
    return;
  }
  for (int i = 0; i < StatusBarIcons::Count; ++i) {
    const Rect cell = cellRect(i);
    if (mappedInput.wasTapInRect(cell.x, cell.y, cell.width, cell.height)) {
      choose(i);
      return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    choose(selectedIndex);
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, StatusBarIcons::Count);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, StatusBarIcons::Count);
    requestUpdate();
  });
}

void StatusBarIconPickerActivity::render(RenderLock&&) {
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  renderer.clearScreen();
  const Rect header = headerRect();
  const char* title = tr(STR_SB_GROUP_ICONS);
  if (mappedInput.hasTouchHardware()) {
    auto target = makeUiTarget(renderer);
    TouchHeaderBackButton::draw(renderer, target, header, title, readerContext, 0, nullptr,
                                TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, false);
  } else {
    GUI.drawHeader(renderer, header, title, nullptr, readerContext, false);
  }
  for (int i = 0; i < StatusBarIcons::Count; ++i) {
    const Rect cell = cellRect(i);
    const bool inktea = UITheme::isInktea();
    const bool focused = i == selectedIndex && (inktea ? ButtonFocus::shown() : !mappedInput.hasTouchHardware());
    renderer.drawRoundedRect(cell.x, cell.y, cell.width, cell.height, focused ? 3 : 1, 12, true);
    // inktea draws icons at 24 px, centered in the 28 px slot so the names stay where they were.
    constexpr int iconSlot = 28;
    const int iconSize = inktea ? 24 : iconSlot;
    const int iconY = cell.y + 10 + (iconSlot - iconSize) / 2;
    StatusBarIcons::draw(renderer, i, cell.x + (cell.width - iconSize) / 2, iconY, iconSize);
    const char* name = I18N.get(StatusBarIcons::label(i));
    renderer.drawText(UI_10_FONT_ID, cell.x + (cell.width - renderer.getTextWidth(UI_10_FONT_ID, name)) / 2,
                      cell.y + 10 + iconSlot + 8, name);
  }
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
