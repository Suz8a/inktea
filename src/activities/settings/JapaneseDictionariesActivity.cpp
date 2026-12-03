#include "JapaneseDictionariesActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "components/ButtonFocus.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
#include "fontIds.h"
#include "util/DictionaryActivityUtils.h"

void JapaneseDictionariesActivity::onEnter() {
  Activity::onEnter();
  config_.refreshInstalled();
  selected_ = 0;
  dirty_ = false;
  requestUpdate();
}

void JapaneseDictionariesActivity::onExit() {
  if (dirty_) config_.save();
  Activity::onExit();
}

void JapaneseDictionariesActivity::close() {
  if (dirty_) config_.save();
  dirty_ = false;
  DictUtils::cancelAndFinish(*this);
}

void JapaneseDictionariesActivity::toggle(const int index) {
  auto& items = config_.items();
  if (index < 0 || index >= static_cast<int>(items.size())) return;
  items[static_cast<size_t>(index)].enabled = !items[static_cast<size_t>(index)].enabled;
  selected_ = index;
  dirty_ = true;
  requestUpdate();
}

void JapaneseDictionariesActivity::move(const int index, const int delta) {
  auto& items = config_.items();
  const int target = index + delta;
  if (index < 0 || target < 0 || index >= static_cast<int>(items.size()) || target >= static_cast<int>(items.size()))
    return;
  std::swap(items[static_cast<size_t>(index)], items[static_cast<size_t>(target)]);
  selected_ = target;
  dirty_ = true;
  requestUpdate();
}

void JapaneseDictionariesActivity::loop() {
  if (TouchHeaderBackButton::wasTapped(mappedInput, renderer) ||
      mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    close();
    return;
  }
  const int count = static_cast<int>(config_.items().size());
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y) && rowHeight_ > 0 && y >= listTop_) {
    const int row = (y - listTop_) / rowHeight_;
    if (row < count) {
      if (x >= arrowsLeft_ && x < arrowsLeft_ + arrowWidth_) {
        move(row, -1);
      } else if (x >= arrowsLeft_ + arrowWidth_) {
        move(row, 1);
      } else {
        toggle(row);
      }
    }
    return;
  }
  if (count == 0) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    toggle(selected_);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    selected_ = std::max(0, selected_ - 1);
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    selected_ = std::min(count - 1, selected_ + 1);
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    move(selected_, -1);
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    move(selected_, 1);
  }
}

void JapaneseDictionariesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
  TouchHeaderBackButton::draw(renderer, header, tr(STR_JP_DICTIONARIES), false);

  const auto& metrics = UITheme::getInstance().getMetrics();
  // Japanese dictionary names draw through the UI Fallback Font when one is selected.
  const int font = renderer.filenameFontId(UI_12_FONT_ID);
  const int smallFont = renderer.filenameFontId(UI_10_FONT_ID);
  const int side = metrics.contentSidePadding;
  const int width = renderer.getScreenWidth();
  int y = header.y + header.height + metrics.verticalSpacing;

  // How the screen works, in one wrapped line or two.
  for (const auto& line : renderer.wrappedText(smallFont, tr(STR_JP_DICTIONARIES_HELP), width - 2 * side, 3)) {
    renderer.drawText(smallFont, side, y, line.c_str(), true);
    y += renderer.getLineHeight(smallFont);
  }
  y += metrics.verticalSpacing;

  const auto& items = config_.items();
  listTop_ = y;
  rowHeight_ = std::max(metrics.listRowHeight, renderer.getLineHeight(font) + 16);
  arrowWidth_ = rowHeight_;
  arrowsLeft_ = width - side - 2 * arrowWidth_;
  if (items.empty() &&
      !GUI.drawEmptyState(renderer,
                          Rect{0, y, width, renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - y},
                          &icon_ik_book_56, tr(STR_JP_DICT_NOT_INSTALLED), tr(STR_INKTEA_EMPTY_DICT_HINT))) {
    renderer.drawText(font, side, y + 8, tr(STR_JP_DICT_NOT_INSTALLED), true);
  }
  if (UITheme::isInktea()) {
    renderInktea(items);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }
  const int box = renderer.getLineHeight(font) - 6;
  for (size_t i = 0; i < items.size(); ++i) {
    const auto& item = items[i];
    const int rowY = listTop_ + static_cast<int>(i) * rowHeight_;
    if (static_cast<int>(i) == selected_ && !mappedInput.hasTouch()) {
      renderer.fillRectDither(side - 6, rowY, width - 2 * side + 12, rowHeight_, Color::LightGray);
    }
    // Check box, then the position and the name.
    const int boxY = rowY + (rowHeight_ - box) / 2;
    renderer.drawRect(side, boxY, box, box, 2, true);
    if (item.enabled) renderer.fillRect(side + 5, boxY + 5, box - 10, box - 10, true);
    char label[96];
    snprintf(label, sizeof(label), "%d. %s", static_cast<int>(i) + 1, item.name.c_str());
    const int textX = side + box + 14;
    const std::string shown = renderer.truncatedText(font, label, arrowsLeft_ - textX - 8);
    renderer.drawText(font, textX, rowY + (rowHeight_ - renderer.getLineHeight(font)) / 2, shown.c_str(), true);
    if (!item.enabled) {
      const int midY = rowY + rowHeight_ / 2;
      renderer.drawLine(textX, midY, textX + renderer.getTextWidth(font, shown.c_str()), midY, true);
    }
    // ▲ ▼ move buttons.
    const int cx = arrowsLeft_ + arrowWidth_ / 2;
    const int cy = rowY + rowHeight_ / 2;
    const int s = rowHeight_ / 5;
    if (i > 0) {
      const int xs[] = {cx - s, cx + s, cx};
      const int ys[] = {cy + s / 2, cy + s / 2, cy - s};
      renderer.fillPolygon(xs, ys, 3, true);
    }
    if (i + 1 < items.size()) {
      const int dx = cx + arrowWidth_;
      const int xs[] = {dx - s, dx + s, dx};
      const int ys[] = {cy - s / 2, cy - s / 2, cy + s};
      renderer.fillPolygon(xs, ys, 3, true);
    }
    renderer.drawLine(side, rowY + rowHeight_ - 1, width - side, rowY + rowHeight_ - 1, true);
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

// inktea look: 56 px rows with a 1 px frame (3 px when selected by the buttons), radius 12, an 8 px gap, the
// dot switch for shown/hidden, and two 44 x 44 move buttons.
void JapaneseDictionariesActivity::renderInktea(const std::vector<JapaneseDictionaryConfig::Item>& items) {
  constexpr int kRow = 56;
  constexpr int kGap = 8;
  constexpr int kButton = 44;
  const int font = renderer.filenameFontId(UI_12_FONT_ID);
  const int side = 16;
  const int width = renderer.getScreenWidth();
  rowHeight_ = kRow + kGap;
  arrowWidth_ = kButton;
  arrowsLeft_ = width - side - 8 - 2 * kButton;
  for (size_t i = 0; i < items.size(); ++i) {
    const auto& item = items[i];
    const int rowY = listTop_ + static_cast<int>(i) * rowHeight_;
    const bool selected = static_cast<int>(i) == selected_ && ButtonFocus::shown();
    renderer.drawRoundedRect(side, rowY, width - 2 * side, kRow, selected ? 3 : 1, 12, true);
    drawLucideIcon(renderer, item.enabled ? icon_ik_switch_on : icon_ik_switch_off, side + 12,
                   rowY + (kRow - icon_ik_switch_on.h) / 2);
    const int textX = side + 12 + icon_ik_switch_on.w + 12;
    char label[96];
    snprintf(label, sizeof(label), "%d. %s", static_cast<int>(i) + 1, item.name.c_str());
    const std::string shown = renderer.truncatedText(font, label, arrowsLeft_ - textX - 8);
    const int textY = rowY + (kRow - renderer.getLineHeight(font)) / 2;
    renderer.drawText(font, textX, textY, shown.c_str(), true);
    if (!item.enabled) {
      renderer.drawLine(textX, rowY + kRow / 2, textX + renderer.getTextWidth(font, shown.c_str()), rowY + kRow / 2,
                        true);
    }
    const int cy = rowY + kRow / 2;
    const int s = 8;
    if (i > 0) {
      const int cx = arrowsLeft_ + kButton / 2;
      const int xs[] = {cx - s, cx + s, cx};
      const int ys[] = {cy + s / 2, cy + s / 2, cy - s};
      renderer.fillPolygon(xs, ys, 3, true);
    }
    if (i + 1 < items.size()) {
      const int cx = arrowsLeft_ + kButton + kButton / 2;
      const int xs[] = {cx - s, cx + s, cx};
      const int ys[] = {cy - s / 2, cy - s / 2, cy + s};
      renderer.fillPolygon(xs, ys, 3, true);
    }
  }
}
