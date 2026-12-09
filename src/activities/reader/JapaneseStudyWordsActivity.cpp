#include "JapaneseStudyWordsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>

#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/ButtonFocus.h"
#include "components/CompactHeader.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/icons/inkteaIcons.h"
#include "fontIds.h"

namespace {
constexpr int kMargin = 20;
constexpr int kRowPad = 8;
constexpr int kButtonH = 56;
}  // namespace

void JapaneseStudyWordsActivity::onEnter() {
  Activity::onEnter();
  {
    RenderLock lock(*this);
    filenameFontSystem.ensureLoaded(renderer);  // Japanese in the interface fonts
  }
  reload();
  requestUpdate();
}

void JapaneseStudyWordsActivity::reload() {
  if (!JapaneseStudyWords::buildIndex(offsets_)) LOG_ERR("JPSW", "Cannot list study words");
  std::reverse(offsets_.begin(), offsets_.end());
  selected_ = std::clamp(selected_, 0, std::max(0, static_cast<int>(offsets_.size()) - 1));
  top_ = std::min(top_, selected_);
  visible_.clear();
}

void JapaneseStudyWordsActivity::loadVisible() {
  visible_.clear();
  for (int i = top_; i < top_ + rows_ && i < static_cast<int>(offsets_.size()); ++i) {
    JapaneseStudyWord word;
    if (!JapaneseStudyWords::readAt(offsets_[i], word)) word.headword = "?";
    visible_.push_back(std::move(word));
  }
}

void JapaneseStudyWordsActivity::select(const int index) {
  const int count = static_cast<int>(offsets_.size());
  selected_ = std::clamp(index, 0, count);
  const int previousTop = top_;
  if (selected_ < count) {
    if (selected_ < top_) top_ = selected_;
    if (selected_ >= top_ + rows_) top_ = selected_ - rows_ + 1;
  }
  if (top_ != previousTop) visible_.clear();
  status_.clear();
  requestUpdate();
}

void JapaneseStudyWordsActivity::openDetail(const int index) {
  if (index < 0 || index >= static_cast<int>(offsets_.size())) return;
  selected_ = index;
  detail_ = true;
  status_.clear();
  requestUpdate();
}

void JapaneseStudyWordsActivity::exportWords() {
  int count = 0;
  char text[96];
  if (JapaneseStudyWords::exportAnki(count)) {
    snprintf(text, sizeof(text), tr(STR_JP_EXPORT_DONE_FORMAT), count);
  } else {
    snprintf(text, sizeof(text), "%s", tr(STR_JP_EXPORT_FAILED));
  }
  status_ = text;
  requestUpdate();
}

void JapaneseStudyWordsActivity::confirmRemove() {
  if (selected_ < 0 || selected_ >= static_cast<int>(offsets_.size())) return;
  const uint32_t offset = offsets_[selected_];
  JapaneseStudyWord word;
  JapaneseStudyWords::readAt(offset, word);
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, tr(STR_JP_REMOVE_WORD_CONFIRM),
                                                              word.headword, false, true);
  if (!confirmation) {
    LOG_ERR("JPSW", "OOM: remove confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation), [this, offset](const ActivityResult& result) {
    if (!result.isCancelled && JapaneseStudyWords::removeAt(offset)) {
      detail_ = false;
      reload();
    }
    requestUpdate();
  });
}

void JapaneseStudyWordsActivity::loop() {
  const auto back = [this]() {
    if (detail_) {
      detail_ = false;
      requestUpdate();
    } else {
      finish();
    }
  };
  if (TouchHeaderBackButton::wasTapped(mappedInput, TouchHeaderBackButton::compactHeaderRect(renderer))) {
    back();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    mappedInput.suppressNextBackRelease();
    back();
    return;
  }
  const int count = static_cast<int>(offsets_.size());
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (button_.contains(x, y)) {
      if (detail_) {
        confirmRemove();
      } else if (count > 0) {
        exportWords();
      }
    } else if (!detail_ && listBox_.contains(x, y)) {
      openDetail(top_ + (y - listBox_.y) / std::max(1, listBox_.height / std::max(1, rows_)));
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (detail_) {
      confirmRemove();
    } else if (selected_ < count) {
      openDetail(selected_);
    } else if (count > 0) {
      exportWords();
    }
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (!detail_ && (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down)) {
    const int delta = swipe == MappedInputManager::SwipeDir::Up ? rows_ : -rows_;
    const int next = std::clamp(top_ + delta, 0, std::max(0, (count - 1) / rows_ * rows_));
    if (next != top_) {
      top_ = selected_ = next;
      visible_.clear();
      status_.clear();
      requestUpdate();
    }
    return;
  }
  if (!detail_) {
    navigator_.onNextRelease([this] { select(selected_ + 1); });
    navigator_.onPreviousRelease([this] { select(selected_ - 1); });
  }
}

int JapaneseStudyWordsActivity::drawWrapped(const int fontId, const std::string& text, const int x, int y,
                                            const int width, const int maxLines) const {
  const int lineH = renderer.getLineHeight(fontId);
  std::string line;
  int lines = 0;
  const auto emit = [&]() {
    renderer.drawText(fontId, x, y, line.c_str());
    y += lineH;
    line.clear();
    ++lines;
  };
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    std::string candidate = line;
    utf8AppendCodepoint(cp, candidate);
    if (!line.empty() && renderer.getTextWidth(fontId, candidate.c_str()) > width) {
      // Latin text breaks at the last space; Japanese before any character.
      const size_t space = cp < 0x2E80 ? line.rfind(' ') : std::string::npos;
      std::string rest;
      if (space != std::string::npos && space > 0) {
        rest = line.substr(space + 1);
        line.resize(space);
      }
      emit();
      if (lines >= maxLines) return y;
      line = rest;
      utf8AppendCodepoint(cp, line);
    } else {
      line.swap(candidate);
    }
  }
  if (!line.empty()) emit();
  return y;
}

void JapaneseStudyWordsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const bool inktea = UITheme::isInktea();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int hintReserve = UITheme::getButtonHintsReserve(renderer);
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, hintReserve > 0, false);
  int y = 0;
  if (mappedInput.hasTouchHardware()) {
    TouchHeaderBackButton::drawCompact(renderer, tr(STR_JP_STUDY_WORDS), false, false,
                                       TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, 0);
    const Rect header = TouchHeaderBackButton::compactHeaderRect(renderer);
    y = header.y + header.height;
  } else {
    const Rect header = UITheme::getHeaderRect(renderer, CompactHeader::height(metrics), safe);
    CompactHeader::drawTitle(renderer, tr(STR_JP_STUDY_WORDS), false, &header);
    y = header.y + header.height;
  }
  y += 8;
  const int x = safe.x + kMargin;
  const int width = safe.width - 2 * kMargin;
  const int bottom = safe.y + safe.height - 8;
  const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
  const int smallH = renderer.getLineHeight(UI_10_FONT_ID);
  const int count = static_cast<int>(offsets_.size());
  button_ = {x, bottom - kButtonH, width, kButtonH};
  const char* buttonLabel = nullptr;

  if (count == 0) {
    if (!GUI.drawEmptyState(renderer, Rect{safe.x, y, safe.width, bottom - y}, &icon_ik_japanese_study_words_56,
                            tr(STR_JP_STUDY_WORDS_EMPTY), tr(STR_INKTEA_EMPTY_STUDY_HINT))) {
      renderer.drawCenteredText(UI_10_FONT_ID, y + (bottom - y) / 2, tr(STR_JP_STUDY_WORDS_EMPTY));
    }
    button_ = {};
  } else if (detail_) {
    JapaneseStudyWord word;
    JapaneseStudyWords::readAt(offsets_[selected_], word);
    y = drawWrapped(UI_12_FONT_ID, word.headword, x, y + 8, width, 2);
    y = drawWrapped(UI_10_FONT_ID, word.reading, x, y, width, 2);
    y = drawWrapped(UI_12_FONT_ID, word.meaning, x, y + 12, width, 6);
    renderer.drawLine(x, y + 10, x + width, y + 10);
    y = drawWrapped(UI_12_FONT_ID, word.sentence, x, y + 20, width, 10);
    renderer.drawLine(x, y + 10, x + width, y + 10);
    y = drawWrapped(UI_10_FONT_ID, word.book, x, y + 20, width, 3);
    drawWrapped(UI_10_FONT_ID, word.dictionary, x, y, width, 1);
    buttonLabel = tr(STR_JP_REMOVE_WORD);
  } else {
    const int rowH = titleH + smallH + 2 * kRowPad;
    const int statusH = smallH + 8;
    const int available = button_.y - statusH - y;
    const int rows = std::max(1, available / rowH);
    if (rows != rows_) {
      rows_ = rows;
      top_ = selected_ < count ? selected_ / rows_ * rows_ : top_;
      visible_.clear();
    }
    if (visible_.empty()) loadVisible();
    listBox_ = {x, y, width, rowH * rows_};
    for (int i = 0; i < static_cast<int>(visible_.size()); ++i) {
      const JapaneseStudyWord& word = visible_[i];
      const int rowY = y + i * rowH;
      std::string title = word.headword;
      if (!word.reading.empty() && word.reading != word.headword) title += "  " + word.reading;
      renderer.drawText(UI_12_FONT_ID, x + 8, rowY + kRowPad,
                        renderer.truncatedText(UI_12_FONT_ID, title.c_str(), width - 16).c_str());
      renderer.drawText(UI_10_FONT_ID, x + 8, rowY + kRowPad + titleH,
                        renderer.truncatedText(UI_10_FONT_ID, word.meaning.c_str(), width - 16).c_str());
      renderer.drawLine(x, rowY + rowH - 1, x + width, rowY + rowH - 1);
      if (inktea && ButtonFocus::shown() && top_ + i == selected_)
        renderer.drawRoundedRect(x, rowY, width, rowH - 2, 3, 8, true);  // inktea 3 px focus frame
      else if (!inktea && !mappedInput.hasTouchHardware() && top_ + i == selected_)
        renderer.drawRect(x, rowY, width, rowH - 2, 2, true);
    }
    char position[32];
    snprintf(position, sizeof(position), "%d-%d / %d", top_ + 1, top_ + static_cast<int>(visible_.size()), count);
    renderer.drawCenteredText(
        UI_10_FONT_ID, button_.y - statusH,
        renderer.truncatedText(UI_10_FONT_ID, status_.empty() ? position : status_.c_str(), width).c_str());
    buttonLabel = tr(STR_JP_EXPORT_ANKI);
  }

  if (buttonLabel) {
    if (inktea) {
      // inktea button: 2 px frame, radius 12; the 3 px focus frame only after a button press.
      const bool focused = ButtonFocus::shown() && (detail_ || selected_ == count);
      renderer.drawRoundedRect(button_.x, button_.y, button_.width, button_.height, focused ? 3 : 2, 12, true);
    } else {
      const bool focused = !mappedInput.hasTouchHardware() && (detail_ || selected_ == count);
      renderer.drawRoundedRect(button_.x, button_.y, button_.width, button_.height, focused ? 4 : 2, 6, true);
    }
    const int labelW = renderer.getTextWidth(UI_12_FONT_ID, buttonLabel, EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, button_.x + (button_.width - labelW) / 2,
                      button_.y + (button_.height - titleH) / 2, buttonLabel, true, EpdFontFamily::BOLD);
  }
  if (hintReserve > 0) {
    const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), count ? tr(STR_SELECT) : "",
                                              tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
