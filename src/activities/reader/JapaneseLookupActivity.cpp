#include "JapaneseLookupActivity.h"

#include <DictIndex.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Utf8.h>

#include <algorithm>
#include <cstring>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/DictionaryActivityUtils.h"

namespace {

constexpr int kPanelPadding = 14;
constexpr int kBorder = 2;

uint32_t firstCodepoint(const std::string& text) {
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  return utf8NextCodepoint(&p);
}

bool isJapaneseCodepoint(const uint32_t cp) {
  return (cp >= 0x3040 && cp <= 0x30FF) ||  // kana
         (cp >= 0x3400 && cp <= 0x4DBF) ||  // CJK extension A
         (cp >= 0x4E00 && cp <= 0x9FFF) ||  // CJK unified
         (cp >= 0xF900 && cp <= 0xFAFF) ||  // compatibility ideographs
         (cp >= 0xFF66 && cp <= 0xFF9F) ||  // half-width katakana
         cp == 0x3005 || cp == 0x3006 || cp == 0x30FC;  // 々 〆 ー
}

// Drops the converter's hidden reading annotations: ｛furigana｝ and ｟pitch｠ after 【reading】.
std::string cleanReadingLine(const std::string& line) {
  std::string out;
  out.reserve(line.size());
  int hidden = 0;
  const auto* p = reinterpret_cast<const unsigned char*>(line.c_str());
  while (uint32_t cp = utf8NextCodepoint(&p)) {
    if (cp == 0xFF5B || cp == 0xFF5F) {  // ｛ ｟
      ++hidden;
      continue;
    }
    if (cp == 0xFF5D || cp == 0xFF60) {  // ｝ ｠
      if (hidden > 0) --hidden;
      continue;
    }
    if (cp == 0x1F) {  // pitch separator: the rest of the reading is pitch data
      hidden = 1000;
      continue;
    }
    if (hidden == 0) utf8AppendCodepoint(cp, out);
  }
  return out;
}

}  // namespace

JapaneseLookupActivity::JapaneseLookupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                               std::string scanText, const uint32_t precedingCp, const int fontId,
                                               const int tapY, std::string bookReading)
    : Activity("JapaneseLookup", renderer, mappedInput),
      scanText_(std::move(scanText)),
      precedingCp_(precedingCp),
      fontId_(fontId),
      tapY_(tapY),
      bookReading_(std::move(bookReading)) {}

bool JapaneseLookupActivity::startsWithJapanese(const std::string& text) {
  return !text.empty() && isJapaneseCodepoint(firstCodepoint(text));
}

void JapaneseLookupActivity::onEnter() {
  Activity::onEnter();
  found_ = false;
  laidOut_ = false;
  page_ = 0;
  if (!DictIndex::isAvailable()) {
    LOG_INF("JPL", "No Japanese dictionary at %s", DictIndex::vocabIdxPath());
    requestUpdate();
    return;
  }
  WordLookupResult result;
  if (WordLookup::lookup(scanText_, 0, result, true, precedingCp_) && !result.entry.definition.empty()) {
    found_ = true;
    headword_ = result.entry.headword;
    matchedText_ = scanText_.substr(0, std::min(result.matchLength, scanText_.size()));
    std::string body;
    // The book's own furigana for this word, when the dictionary reads it differently.
    if (!bookReading_.empty() &&
        result.entry.definition.find("\xE3\x80\x90" + bookReading_) == std::string::npos) {  // 【reading
      body += tr(STR_JP_IN_THIS_BOOK);
      body += " ";
      body += bookReading_;
      body += "\n";
    }
    body += result.entry.definition;
    // Kanji pages, when a kanji dictionary is installed: one entry per character of the word.
    const auto* p = reinterpret_cast<const unsigned char*>(headword_.c_str());
    int kanjiPages = 0;
    while (uint32_t cp = utf8NextCodepoint(&p)) {
      if (kanjiPages >= 4 || cp < 0x3400) continue;
      char utf8[5] = {};
      utf8AppendCodepoint(utf8, cp);
      DictEntry kanji;
      if (DictIndex::lookupKanji(utf8, kanji) && !kanji.definition.empty()) {
        body += "\n\n";
        body += utf8;
        body += "\n";
        body += kanji.definition;
        ++kanjiPages;
      }
    }
    lines_.clear();
    lines_.push_back(body);  // wrapped on first render, when the panel size is known
  } else {
    LOG_INF("JPL", "No entry for lookup text");
  }
  DictIndex::releaseCaches();
  requestUpdate();
}

void JapaneseLookupActivity::onExit() {
  DictIndex::releaseCaches();
  lines_.clear();
  lines_.shrink_to_fit();
  Activity::onExit();
}

void JapaneseLookupActivity::wrapInto(const std::string& text, const int maxWidth) {
  std::vector<std::string> out;
  size_t lineStart = 0;
  while (lineStart <= text.size()) {
    size_t lineEnd = text.find('\n', lineStart);
    if (lineEnd == std::string::npos) lineEnd = text.size();
    std::string raw = text.substr(lineStart, lineEnd - lineStart);
    if (raw.rfind("\xE3\x80\x90", 0) == 0) raw = cleanReadingLine(raw);  // 【reading】 line
    if (raw.empty()) {
      out.emplace_back();
    } else {
      // Break at the last space when the line has one (Latin glosses), otherwise before the
      // character that overflows (Japanese has no spaces).
      std::string current;
      size_t lastSpace = std::string::npos;
      const auto* p = reinterpret_cast<const unsigned char*>(raw.c_str());
      while (uint32_t cp = utf8NextCodepoint(&p)) {
        std::string candidate = current;
        utf8AppendCodepoint(cp, candidate);
        if (!current.empty() && renderer.getTextWidth(fontId_, candidate.c_str()) > maxWidth) {
          if (cp != ' ' && lastSpace != std::string::npos && lastSpace > 0) {
            out.push_back(current.substr(0, lastSpace));
            current = current.substr(lastSpace + 1);
          } else {
            out.push_back(current);
            current.clear();
          }
          lastSpace = std::string::npos;
          if (cp == ' ') continue;
          utf8AppendCodepoint(cp, current);
        } else {
          current.swap(candidate);
        }
        if (cp == ' ') lastSpace = current.size() - 1;
      }
      if (!current.empty()) out.push_back(current);
    }
    if (lineEnd >= text.size()) break;
    lineStart = lineEnd + 1;
  }
  // Collapse runs of blank lines.
  lines_.clear();
  for (auto& line : out) {
    if (line.empty() && (lines_.empty() || lines_.back().empty())) continue;
    lines_.push_back(std::move(line));
  }
  while (!lines_.empty() && lines_.back().empty()) lines_.pop_back();
}

void JapaneseLookupActivity::layoutPanel() {
  const int screenW = renderer.getScreenWidth();
  const int screenH = renderer.getScreenHeight();
  int insetTop = 0, insetRight = 0, insetBottom = 0, insetLeft = 0;
  renderer.getOrientedViewableTRBL(&insetTop, &insetRight, &insetBottom, &insetLeft);
  const int margin = 8;
  panel_.x = insetLeft + margin;
  panel_.width = screenW - insetLeft - insetRight - 2 * margin;
  panel_.height = (screenH - insetTop - insetBottom) * 11 / 20;
  // The panel takes the half of the screen away from the tapped word, so the word stays visible.
  panel_.y = tapY_ > screenH / 2 ? insetTop + margin : screenH - insetBottom - margin - panel_.height;

  if (found_ && lines_.size() == 1) {
    const std::string body = lines_.front();
    renderer.ensureSdCardFontReady(fontId_, body.c_str(), 0x03);
    wrapInto(body, panel_.width - 2 * kPanelPadding);
  }
  const int lineH = std::max(1, renderer.getLineHeight(fontId_));
  const int headH = renderer.getLineHeight(fontId_) + kPanelPadding;
  const int footH = renderer.getLineHeight(SMALL_FONT_ID) + kPanelPadding / 2;
  linesPerPage_ = std::max(1, (panel_.height - 2 * kPanelPadding - headH - footH) / lineH);
  pageCount_ = std::max(1, (static_cast<int>(lines_.size()) + linesPerPage_ - 1) / linesPerPage_);
  laidOut_ = true;
}

void JapaneseLookupActivity::changePage(const int delta) {
  const int next = std::clamp(page_ + delta, 0, pageCount_ - 1);
  if (next == page_) return;
  page_ = next;
  requestUpdate();
}

void JapaneseLookupActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    DictUtils::cancelAndFinish(*this);
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Left) {
    changePage(1);
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down || swipe == MappedInputManager::SwipeDir::Right) {
    changePage(-1);
    return;
  }
  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    const bool inside = x >= panel_.x && x < panel_.x + panel_.width && y >= panel_.y && y < panel_.y + panel_.height;
    if (!inside || !found_ || pageCount_ <= 1) {
      DictUtils::cancelAndFinish(*this);
      return;
    }
    // Inside the panel: the left half pages back, the right half forward.
    changePage(x < panel_.x + panel_.width / 2 ? -1 : 1);
    return;
  }
  const bool next = mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Down) ||
                    DictUtils::dictionaryPageButtonTriggered(mappedInput, false);
  const bool prev = mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                    DictUtils::dictionaryPageButtonTriggered(mappedInput, true);
  if (next) changePage(1);
  if (prev) changePage(-1);
}

void JapaneseLookupActivity::render(RenderLock&&) {
  if (!laidOut_) layoutPanel();

  renderer.fillRect(panel_.x, panel_.y, panel_.width, panel_.height, false);
  renderer.drawRect(panel_.x, panel_.y, panel_.width, panel_.height, kBorder, true);

  const int left = panel_.x + kPanelPadding;
  int y = panel_.y + kPanelPadding;
  const int lineH = renderer.getLineHeight(fontId_);

  if (!found_) {
    const char* message = DictIndex::isAvailable() ? tr(STR_JP_NO_ENTRY) : tr(STR_JP_DICT_NOT_INSTALLED);
    // The first few characters of the tapped text, cut on a codepoint boundary.
    std::string shown;
    const auto* p = reinterpret_cast<const unsigned char*>(scanText_.c_str());
    for (int n = 0; n < 6; ++n) {
      const uint32_t cp = utf8NextCodepoint(&p);
      if (!cp) break;
      utf8AppendCodepoint(cp, shown);
    }
    renderer.ensureSdCardFontReady(fontId_, shown.c_str(), 0x03);
    renderer.drawText(fontId_, left, y, shown.c_str(), true, EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, left, y + lineH + kPanelPadding, message, true);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  // Headword, with the page text it matched when that differs (a conjugated form).
  std::string head = headword_;
  if (!matchedText_.empty() && matchedText_ != headword_) {
    head += "  \xE2\x86\x90 ";  // ←
    head += matchedText_;
  }
  renderer.drawText(fontId_, left, y, head.c_str(), true, EpdFontFamily::BOLD);
  y += lineH + kPanelPadding / 2;
  renderer.drawLine(left, y - kPanelPadding / 4, panel_.x + panel_.width - kPanelPadding, y - kPanelPadding / 4, true);

  const int first = page_ * linesPerPage_;
  const int last = std::min(static_cast<int>(lines_.size()), first + linesPerPage_);
  {
    std::string visible = head;
    for (int i = first; i < last; ++i) visible += lines_[static_cast<size_t>(i)];
    renderer.ensureSdCardFontReady(fontId_, visible.c_str(), 0x03);
  }
  for (int i = first; i < last; ++i) {
    if (!lines_[static_cast<size_t>(i)].empty()) {
      renderer.drawText(fontId_, left, y, lines_[static_cast<size_t>(i)].c_str(), true);
    }
    y += lineH;
  }

  // Footer: dictionary name and page.
  char footer[64];
  const char* title = DictIndex::slotTitle(DictIndex::DICT_JMDICT);
  if (pageCount_ > 1) {
    snprintf(footer, sizeof(footer), "%s  %d/%d", (title && *title) ? title : "JMdict", page_ + 1, pageCount_);
  } else {
    snprintf(footer, sizeof(footer), "%s", (title && *title) ? title : "JMdict");
  }
  const int footY = panel_.y + panel_.height - kPanelPadding / 2 - renderer.getLineHeight(SMALL_FONT_ID);
  const int footW = renderer.getTextWidth(SMALL_FONT_ID, footer);
  renderer.drawText(SMALL_FONT_ID, panel_.x + panel_.width - kPanelPadding - footW, footY, footer, true);

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
