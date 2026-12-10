#include "InkteaTheme.h"

#include <FreeInkUI.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/BookReadingStats.h"
#include "activities/reader/DailyReadingStats.h"
#include "activities/reader/GlobalReadingStats.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "components/ButtonFocus.h"
#include "components/TouchRegistry.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
#include "components/themes/inktea/InkteaDefaultCover.h"
#include "fontIds.h"

namespace {
namespace fui = freeink::ui;

constexpr int kPopupHalo = 8;      // white margin around the frame so the card never touches the page text
constexpr int kEmptyIconGap = 16;  // icon to message
constexpr int kEmptyHintGap = 8;   // message to hint

fui::BoxStyle outlined(const int borderWidth, const int radius) {
  fui::BoxStyle style;
  style.background = fui::Paint::solid(fui::Color::White);
  style.foreground = fui::Paint::solid(fui::Color::Black);
  style.border = fui::Paint::solid(fui::Color::Black);
  style.borderWidth = static_cast<uint8_t>(borderWidth);
  style.radius = static_cast<uint8_t>(radius);
  return style;
}

struct SettingIconEntry {
  StrId id;
  const freeink::Icon* icon;
};

// One glyph per meaning (board StdSwitch / StdIcons*). Rows without an entry keep no icon.
const SettingIconEntry kSettingIcons[] = {
    // Display
    {StrId::STR_SLEEP_SCREEN, &icon_ik_sleep_screen_24},
    {StrId::STR_FRONTLIGHT, &icon_ik_frontlight_24},
    {StrId::STR_STATUS_BAR, &icon_ik_status_bars_24},
    {StrId::STR_SCREEN_CALIBRATION, &icon_ik_screen_calibration_24},
    {StrId::STR_REFRESH_FREQ, &icon_ik_refresh_24},
    {StrId::STR_READER_DARK_MODE, &icon_ik_dark_mode_24},
    {StrId::STR_DARK_MODE_SCHEDULE, &icon_ik_dark_mode_24},
    {StrId::STR_DARK_MODE_ON_AT, &icon_ik_dark_mode_24},
    {StrId::STR_DARK_MODE_OFF_AT, &icon_ik_dark_mode_24},
    {StrId::STR_UI_THEME, &icon_ik_ui_theme_24},
    {StrId::STR_UI_SCALE, &icon_ik_ui_scale_24},
    {StrId::STR_INKTEA_HOME_COVER, &icon_ik_home_cover_24},
    {StrId::STR_INKTEA_DEFAULT_COVER_STYLE, &icon_ik_default_cover_style_24},
    {StrId::STR_SLEEP_COVER_MODE, &icon_ik_cover_mode_24},
    {StrId::STR_SLEEP_COVER_FILTER, &icon_ik_cover_filter_24},
    // Reader
    {StrId::STR_READER_PAGE_LAYOUT, &icon_ik_page_layout_24},
    {StrId::STR_STATUS_BARS, &icon_ik_status_bars_24},
    {StrId::STR_PUBLISHER_PAGE_NUMBERS, &icon_ik_publisher_page_numbers_24},
    {StrId::STR_DISABLE_TOUCHSCREEN, &icon_ik_disable_touchscreen_24},
    {StrId::STR_EMBEDDED_STYLE, &icon_ik_embedded_style_24},
    {StrId::STR_VERTICAL_JAPANESE, &icon_ik_vertical_japanese_24},
    {StrId::STR_FURIGANA_SIZE, &icon_ik_furigana_size_24},
    {StrId::STR_PUBLISHER_FONTS, &icon_ik_publisher_fonts_24},
    {StrId::STR_TEXT_DARKNESS, &icon_ik_text_darkness_24},
    {StrId::STR_TEXT_AA, &icon_ik_text_anti_aliasing_24},
    {StrId::STR_ONE_PASS_TEXT_AA, &icon_ik_one_pass_text_smoothing_24},
    {StrId::STR_RULED_LINES, &icon_ik_ruled_lines_24},
    {StrId::STR_HYPHENATION, &icon_ik_hyphenation_24},
    {StrId::STR_LINE_SPACING, &icon_ik_line_word_spacing_24},
    {StrId::STR_WORD_SPACING, &icon_ik_line_word_spacing_24},
    {StrId::STR_SCREEN_MARGIN, &icon_ik_screen_margins_24},
    {StrId::STR_FOCUS_READING, &icon_ik_focus_reading_24},
    {StrId::STR_JP_STUDY_WORDS, &icon_ik_japanese_study_words_24},
    {StrId::STR_READER_JAPANESE, &icon_ik_japanese_24},
    {StrId::STR_FURIGANA, &icon_ik_japanese_24},
    {StrId::STR_JP_DICTIONARIES, &icon_ik_dictionary_24},
    {StrId::STR_DICTIONARY, &icon_ik_dictionary_24},
    {StrId::STR_IMAGES, &icon_ik_images_24},
    {StrId::STR_READER_FONT_OPTIONS, &icon_ik_font_options_24},
    {StrId::STR_INDEXING_METHOD, &icon_ik_indexing_method_24},
    {StrId::STR_SLEEP_SCREEN_WALLPAPER, &icon_ik_images_24},
    {StrId::STR_QUICK_RESUME_TIMEOUT, &icon_ik_quick_actions_24},
    // Controls
    {StrId::STR_HOME_BUTTON, &icon_ik_home_button_24},
    {StrId::STR_POWER_BUTTON, &icon_ik_power_button_24},
    {StrId::STR_SIDE_BUTTONS, &icon_ik_side_buttons_24},
    {StrId::STR_QUICK_ACTIONS, &icon_ik_quick_actions_24},
    {StrId::STR_TAPS_AND_GESTURES, &icon_ik_taps_gestures_24},
    // System
    {StrId::STR_SYSTEM_DEVICE, &icon_ik_device_24},
    {StrId::STR_SYSTEM_FILES_CACHE, &icon_ik_files_24},
    {StrId::STR_READING_STATS, &icon_ik_reading_stats_24},
    {StrId::STR_SYSTEM_ADVANCED, &icon_ik_advanced_24},
    {StrId::STR_PREPARE_BOOKS_CHARGING, &icon_ik_prepare_books_while_charging_24},
    {StrId::STR_WIFI_NETWORKS, &icon_ik_wi_fi_24},
    {StrId::STR_SYNC_SERVER, &icon_ik_sync_24},
    {StrId::STR_OPDS_SERVERS, &icon_ik_opds_servers_24},
    {StrId::STR_PLUGINS, &icon_ik_plugins_24},
    {StrId::STR_CHECK_UPDATES, &icon_ik_check_for_updates_24},
    {StrId::STR_SD_FIRMWARE_UPDATE, &icon_ik_sd_card_firmware_update_24},
    {StrId::STR_RELEASE_NOTES, &icon_ik_release_notes_24},
    {StrId::STR_ABOUT, &icon_ik_about_24},
};

// Home v6 A geometry (board HomeV6a / HomeV6keys), in screen pixels.
constexpr int kHomeSide = 16;
constexpr int kCardHeight = 252;
constexpr int kCardRadius = 16;
constexpr int kCoverW = 148;
constexpr int kCoverH = 224;
constexpr int kCoverInset = 14;  // card frame to cover box, all sides
constexpr int kTextInset = 178;  // card left edge to the text column
constexpr int kTextRight = 16;
constexpr int kTextTop = 18;
constexpr int kTextBottom = 18;
constexpr int kStatsLineY = 265;  // card top to the "Today / streak" line
constexpr int kRowRadius = 12;
constexpr int kRowMinHeight = 44;
constexpr int kHomeIconSize = 32;

int gCoverWidth = 0;  // width of the last cover drawn (the artwork is cached between renders)

void drawChevron(const GfxRenderer& renderer, const int x, const int y) {
  // 12 x 20 chevron, 2 px stroke.
  for (int t = 0; t < 2; ++t) {
    renderer.drawLine(x + t, y + 2, x + 8 + t, y + 10, true);
    renderer.drawLine(x + 8 + t, y + 10, x + t, y + 18, true);
  }
}

const freeink::Icon* homeIcon(const UIIcon icon, bool& small) {
  small = false;
  switch (icon) {
    case UIIcon::Folder:
      return &icon_ik_files_32;
    case UIIcon::Library:
      return &icon_ik_library_32;
    case UIIcon::Chart:
      return &icon_ik_reading_stats_32;
    case UIIcon::Transfer:
      return &icon_ik_file_transfer_32;
    case UIIcon::Settings:
      return &icon_ik_settings_32;
    case UIIcon::BookmarkIcon:  // Bookmarks / Clippings row: a 32 px glyph like the other Home rows
      return &icon_ik_tab_bookmark_32;
    default:
      break;
  }
  small = true;  // only a 24 px glyph exists: centred in the 32 px slot
  switch (icon) {
    case UIIcon::Plugins:
      return &icon_ik_plugins_24;
    case UIIcon::Recent:
      return &icon_ik_recently_opened_view_24;
    case UIIcon::Book:
    case UIIcon::BookCheck:
      return &icon_ik_book_24;
    case UIIcon::Opds:
      return &icon_ik_opds_servers_24;
    case UIIcon::Wifi:
      return &icon_ik_wi_fi_24;
    case UIIcon::File:
    case UIIcon::Text:
      return &icon_ik_file_24;
    default:
      return nullptr;
  }
}

// "3h 10m left", "45m left", "< 1 min left". Inktea only; the legacy themes keep their own wording.
void formatTimeLeft(const uint32_t seconds, char* buf, const size_t len) {
  const uint32_t minutes = (seconds + 30) / 60;
  if (minutes == 0) {
    snprintf(buf, len, "%s", tr(STR_INKTEA_LESS_THAN_MINUTE_LEFT));
    return;
  }
  char amount[24];
  if (minutes < 60) {
    snprintf(amount, sizeof(amount), "%lum", static_cast<unsigned long>(minutes));
  } else if (minutes % 60 == 0) {
    snprintf(amount, sizeof(amount), "%luh", static_cast<unsigned long>(minutes / 60));
  } else {
    snprintf(amount, sizeof(amount), "%luh %lum", static_cast<unsigned long>(minutes / 60),
             static_cast<unsigned long>(minutes % 60));
  }
  snprintf(buf, len, tr(STR_INKTEA_TIME_LEFT), amount);
}

bool timeLeftSeconds(const BookReadingStats& stats, const float progressPercent, uint32_t& seconds) {
  if (stats.estimatedTimeLeftSeconds > 0) {
    seconds = stats.estimatedTimeLeftSeconds;
    return true;
  }
  if (progressPercent <= 0.0f || progressPercent >= 100.0f || stats.totalReadingSeconds < 120) return false;
  const float progress = progressPercent / 100.0f;
  seconds = static_cast<uint32_t>(static_cast<float>(stats.totalReadingSeconds) * (1.0f - progress) / progress + 0.5f);
  return seconds > 0;
}

// "Today <b>20 min</b>" on the left, "<b>14</b> day streak" on the right, when the clock is set.
void drawTodayLine(const GfxRenderer& renderer, const Rect& card, const int y, const GlobalReadingStats* globalStats) {
  ReadingStatsDateTime now;
  if (!getCurrentLocalReadingStatsDateTime(now) || !now.isValid()) return;
  const int left = card.x + 8;
  const int right = card.x + card.width - 8;
  const int fontId = UI_10_FONT_ID;

  uint32_t todaySeconds = 0;
  DailyReadingStats::secondsFor(readingStatsDayIndex(now.date), todaySeconds);
  char value[32];
  if (todaySeconds == 0) {
    snprintf(value, sizeof(value), tr(STR_SLEEP_TIMER_VALUE_FORMAT), 0u);
  } else {
    BookReadingStats::formatDuration(todaySeconds, value, sizeof(value));
  }
  const char* today = tr(STR_STATS_TODAY_LBL);
  renderer.drawText(fontId, left, y, today, true);
  renderer.drawText(fontId, left + renderer.getTextWidth(fontId, today) + 6, y, value, true, EpdFontFamily::BOLD);

  if (globalStats == nullptr) return;
  const unsigned streak = globalStats->currentReadingStreak(&now.date);
  if (streak == 0) {
    const char* none = tr(STR_STATS_NO_STREAK);
    renderer.drawText(fontId, right - renderer.getTextWidth(fontId, none), y, none, true);
    return;
  }
  char number[12];
  snprintf(number, sizeof(number), "%u", streak);
  const char* format = tr(STR_STATS_DAY_STREAK_FORMAT);  // "%u day streak"
  const char* rest = strstr(format, "%u");
  rest = rest != nullptr ? rest + 2 : " day streak";
  const int restW = renderer.getTextWidth(fontId, rest);
  const int numberW = renderer.getTextWidth(fontId, number, EpdFontFamily::BOLD);
  renderer.drawText(fontId, right - restW - numberW, y, number, true, EpdFontFamily::BOLD);
  renderer.drawText(fontId, right - restW, y, rest, true);
}
}  // namespace

void InkteaTheme::adjustUiTokens(freeink::ui::ThemeTokens& tokens) const {
  // Touch targets and rows: 56 px rows with an 8 px gap, nothing tappable under 44 px.
  tokens.minTouchSize = 44;
  tokens.rowHeight = 56;
  tokens.listTouchMinRowHeight = 56;
  tokens.listTouchRowGap = 8;
  tokens.listRowGap = 8;
  tokens.listRowRadius = 12;
  tokens.listInset = 16;
  tokens.listSidePadding = 16;
  tokens.listScrollWidth = 4;
  tokens.controlRadius = 16;

  // Rows: white, 1 px frame, radius 12. A row selected with the buttons gets the 3 px focus frame, never a black fill.
  fui::StyleSet row;
  row.explicitlySet = true;
  row.normal = outlined(1, 12);
  row.selected = outlined(3, 12);
  row.focused = row.selected;
  row.active = row.selected;
  row.disabled = outlined(1, 12);
  row.disabled.foreground = fui::Paint::dither(fui::Color::LightGray);
  if (!ButtonFocus::shown()) row.selected = row.focused = row.active = row.normal;
  tokens.listRow = row;
  tokens.listSelectionStyle = fui::SelectionStyle::InvertFill;  // the explicit row styles above decide the look

  // Buttons: 2 px frame, radius 16; 3 px when focused.
  fui::StyleSet button;
  button.explicitlySet = true;
  button.normal = outlined(2, 16);
  button.selected = outlined(3, 16);
  button.focused = button.selected;
  button.active = button.selected;
  button.disabled = outlined(1, 16);
  button.disabled.foreground = fui::Paint::dither(fui::Color::LightGray);
  if (!ButtonFocus::shown()) button.selected = button.focused = button.active = button.normal;
  tokens.button = button;

  // Pop-ups and sheets: white card, 2 px frame, radius 18.
  fui::StyleSet popup;
  popup.explicitlySet = true;
  popup.normal = outlined(2, 18);
  popup.selected = popup.normal;
  popup.focused = popup.normal;
  popup.active = popup.normal;
  popup.disabled = popup.normal;
  tokens.popup = popup;
}

Rect InkteaTheme::noticeOuterRect(const Rect& card) {
  const int outer = UITheme::getInstance().getMetrics().popupFrameThickness + kPopupHalo;
  return Rect{card.x - outer, card.y - outer, card.width + outer * 2, card.height + outer * 2};
}

void InkteaTheme::drawNoticeCard(const GfxRenderer& renderer, const Rect& card) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int frame = metrics.popupFrameThickness;
  const int radius = metrics.popupCornerRadius;
  const Rect outer = noticeOuterRect(card);
  // White halo, black frame, white card: no gray or dark backdrop.
  renderer.fillRoundedRect(outer.x, outer.y, outer.width, outer.height, radius + frame + kPopupHalo, Color::White);
  renderer.fillRoundedRect(card.x - frame, card.y - frame, card.width + frame * 2, card.height + frame * 2,
                           radius + frame, Color::Black);
  renderer.fillRoundedRect(card.x, card.y, card.width, card.height, radius, Color::White);
}

Rect InkteaTheme::noticeMessageRect(const GfxRenderer& renderer, const char* message, std::string* visibleText) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int marginX = metrics.popupMarginX;
  const int marginY = metrics.popupMarginY;
  const int outer = metrics.popupFrameThickness + kPopupHalo;
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  auto visible = renderer.truncatedText(UI_12_FONT_ID, message, std::max(0, safe.width - 2 * (marginX + outer)));
  const int textWidth = renderer.getTextWidth(UI_12_FONT_ID, visible.c_str());
  const int textHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int w = textWidth + marginX * 2;
  const int h = textHeight + marginY * 2;
  const int x = safe.x + (safe.width - w) / 2;
  const int y = std::clamp(safe.y + static_cast<int>(safe.height * metrics.popupTopOffsetRatio), safe.y + outer,
                           safe.y + safe.height - h - outer);
  if (visibleText) *visibleText = std::move(visible);
  return Rect{x, y, w, h};
}

Rect InkteaTheme::drawNoticeMessage(const GfxRenderer& renderer, const char* message) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  std::string visible;
  const Rect card = noticeMessageRect(renderer, message, &visible);
  drawNoticeCard(renderer, card);
  const int textWidth = renderer.getTextWidth(UI_12_FONT_ID, visible.c_str());
  const int textX = card.x + (card.width - textWidth) / 2;
  const int textY = card.y + metrics.popupMarginY + metrics.popupTextBaselineOffsetY;
  renderer.drawText(UI_12_FONT_ID, textX, textY, visible.c_str(), true);
  return card;
}

Rect InkteaTheme::drawPopup(const GfxRenderer& renderer, const char* message, const bool preserveBackdrop) const {
  const Rect card = noticeMessageRect(renderer, message);
  const Rect backup = noticeOuterRect(card);
  // Only the popup rectangle (halo included) is retained, briefly, rather than another framebuffer.
  std::unique_ptr<uint8_t[]> backdrop;
  if (preserveBackdrop) {
    const size_t bytes = renderer.getRegionByteSize(backup.x, backup.y, backup.width, backup.height);
    if (bytes != 0) backdrop = makeUniqueNoThrow<uint8_t[]>(bytes);
    if (!backdrop ||
        !renderer.copyRegionToBuffer(backup.x, backup.y, backup.width, backup.height, backdrop.get(), bytes)) {
      LOG_ERR("GUI", "Unable to preserve popup backdrop");
      return Rect{};
    }
  }

  drawNoticeMessage(renderer, message);
  renderer.displayBuffer();
  if (backdrop) {
    renderer.copyBufferToRegion(backup.x, backup.y, backup.width, backup.height, backdrop.get(),
                                renderer.getRegionByteSize(backup.x, backup.y, backup.width, backup.height));
  }
  return card;
}

bool InkteaTheme::keyboardKeyStyles(freeink::ui::StyleSet& styles) const {
  styles.explicitlySet = true;
  styles.normal = outlined(1, 10);
  styles.selected = outlined(3, 10);
  styles.focused = styles.selected;
  styles.active = styles.selected;
  styles.disabled = outlined(1, 10);
  styles.disabled.foreground = fui::Paint::dither(fui::Color::LightGray);
  return true;
}

// The text field is a framed box (2 px, radius 12) around every line of the entry.
void InkteaTheme::drawTextField(const GfxRenderer& renderer, const Rect rect, const int /*textWidth*/,
                                const bool cursorMode, const int contentStartX, const int contentWidth) const {
  const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int x = std::max(0, contentStartX - 15);
  const int w = (contentWidth > 0 ? contentWidth : renderer.getScreenWidth() - 2 * x) + 30;
  const int y = rect.y - 14;
  const int h = rect.height + lineHeight + 28;
  renderer.drawRoundedRect(x, y, w, h, cursorMode ? 3 : 2, 12, true);
}

bool InkteaTheme::drawEmptyState(const GfxRenderer& renderer, const Rect area, const freeink::Icon* icon,
                                 const char* message, const char* hint) const {
  if (message == nullptr || message[0] == '\0') return false;
  const bool hasHint = hint != nullptr && hint[0] != '\0';
  const int maxWidth = std::max(0, area.width - 2 * 24);
  const auto messageLines = renderer.wrappedText(UI_12_FONT_ID, message, maxWidth, 2, EpdFontFamily::BOLD);
  const auto hintLines = hasHint ? renderer.wrappedText(SMALL_FONT_ID, hint, maxWidth, 2) : std::vector<std::string>{};
  const int messageH = renderer.getLineHeight(UI_12_FONT_ID);
  const int hintH = renderer.getLineHeight(SMALL_FONT_ID);
  // Glyphs smaller than 32 px (no large variant yet) are drawn at twice their size.
  const int iconSize = icon == nullptr ? 0 : (icon->h < 32 ? icon->h * 2 : icon->h);
  const int total = iconSize + (iconSize > 0 ? kEmptyIconGap : 0) + messageH * static_cast<int>(messageLines.size()) +
                    (hasHint ? kEmptyHintGap + hintH * static_cast<int>(hintLines.size()) : 0);
  int y = area.y + std::max(0, (area.height - total) / 2);
  if (icon != nullptr) {
    const int ix = area.x + (area.width - iconSize) / 2;
    if (iconSize == icon->h) {
      drawLucideIcon(renderer, *icon, ix, y);
    } else {
      freeink::ui::GfxRendererTarget target(renderer);
      target.bitmap(freeink::ui::Rect{static_cast<int16_t>(ix), static_cast<int16_t>(y), static_cast<int16_t>(iconSize),
                                      static_cast<int16_t>(iconSize)},
                    freeink::ui::bitmapFromIcon(*icon), freeink::ui::BitmapMode::Stretch,
                    freeink::ui::Paint::solid(freeink::ui::Color::Black));
    }
    y += iconSize + kEmptyIconGap;
  }
  for (const auto& line : messageLines) {
    renderer.drawText(
        UI_12_FONT_ID,
        area.x + (area.width - renderer.getTextWidth(UI_12_FONT_ID, line.c_str(), EpdFontFamily::BOLD)) / 2, y,
        line.c_str(), true, EpdFontFamily::BOLD);
    y += messageH;
  }
  if (hasHint) {
    y += kEmptyHintGap;
    for (const auto& line : hintLines) {
      renderer.drawText(SMALL_FONT_ID, area.x + (area.width - renderer.getTextWidth(SMALL_FONT_ID, line.c_str())) / 2,
                        y, line.c_str(), true);
      y += hintH;
    }
  }
  return true;
}

LookupPanelStyle InkteaTheme::lookupPanelStyle() const {
  LookupPanelStyle style;
  style.tabH = 44;
  style.footerH = 44;
  style.saveW = 56;
  style.saveH = 48;
  style.activeBarH = 3;
  style.chipRadius = 8;
  style.buttonRadius = 12;  // Save button on the 16/12/8 scale
  style.footerLabel = true;
  style.noticeCard = true;
  style.compactEmpty = true;
  return style;
}

DrawerStyle InkteaTheme::drawerStyle() const {
  DrawerStyle style;
  style.underlineTabs = true;
  style.framedRows = true;
  style.rowIcons = true;
  style.iconTabs = true;
  style.extraRows = true;
  return style;
}

const freeink::Icon* InkteaTheme::settingIcon(const StrId id) const {
  for (const auto& entry : kSettingIcons) {
    if (entry.id == id) return entry.icon;
  }
  return nullptr;
}

void InkteaTheme::drawRecentBookCover(GfxRenderer& renderer, const Rect rect,
                                      const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                      bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                      const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats,
                                      const float progressPercent, const GlobalReadingStats* globalStats,
                                      const char* currentChapterTitle) const {
  (void)bufferRestored;
  (void)currentChapterTitle;
  const Rect card{rect.x + kHomeSide, rect.y, rect.width - 2 * kHomeSide, kCardHeight};
  const bool hasBook = !recentBooks.empty();
  const bool selected = selectorIndex == 0 && ButtonFocus::shown();
  const int frame = selected ? 3 : 1;

  if (!hasBook) {
    renderer.drawRoundedRect(card.x, card.y, card.width, card.height, frame, kCardRadius, true);
    const int messageH = renderer.getLineHeight(UI_12_FONT_ID);
    const int hintH = renderer.getLineHeight(UI_10_FONT_ID);
    const int top = card.y + (card.height - (messageH + 8 + hintH)) / 2;
    const auto message =
        renderer.truncatedText(UI_12_FONT_ID, tr(STR_NO_OPEN_BOOK), card.width - 48, EpdFontFamily::BOLD);
    renderer.drawText(
        UI_12_FONT_ID,
        card.x + (card.width - renderer.getTextWidth(UI_12_FONT_ID, message.c_str(), EpdFontFamily::BOLD)) / 2, top,
        message.c_str(), true, EpdFontFamily::BOLD);
    const auto hint = renderer.truncatedText(UI_10_FONT_ID, tr(STR_START_READING), card.width - 48);
    renderer.drawText(UI_10_FONT_ID, card.x + (card.width - renderer.getTextWidth(UI_10_FONT_ID, hint.c_str())) / 2,
                      top + messageH + 8, hint.c_str(), true);
  } else {
    TouchRegistry::getInstance().add(card, 0, TouchRegistry::Cover);
    const RecentBook& book = recentBooks[0];
    const int boxX = card.x + kCoverInset;
    const int boxY = card.y + kCoverInset;
    if (gCoverWidth <= 0) gCoverWidth = kCoverW;
    // The artwork is drawn once and kept in the cover buffer; everything else is redrawn each time.
    if (!coverRendered) {
      bool hasCover = false;
      if (inkteaHomeCoverKey() != 0) {
        // Home Cover = Default Cover: drawn in code, the book's thumbnail is never read.
        drawInkteaDefaultCover(renderer, boxX, boxY, SETTINGS.homeCoverStyle, book.title.c_str(), book.author.c_str());
        gCoverWidth = kCoverW;
        hasCover = true;
      } else if (!book.coverBmpPath.empty()) {
        const std::string coverBmpPath = UITheme::getCoverThumbPath(book.coverBmpPath, kCoverH);
        HalFile file;
        if (Storage.openFileForRead("HOME", coverBmpPath, file)) {
          Bitmap bitmap(file);
          if (bitmap.parseHeaders() == BmpReaderError::Ok) {
            gCoverWidth = std::min(bitmap.getWidth(), kCoverW);
            renderer.drawBitmap(bitmap, boxX, boxY, gCoverWidth, kCoverH);
            hasCover = true;
          }
          file.close();
        }
      }
      if (!hasCover) {
        gCoverWidth = kCoverW;
        drawLucideIcon(renderer, icon_ik_book_56, boxX + (kCoverW - icon_ik_book_56.w) / 2,
                       boxY + (kCoverH - icon_ik_book_56.h) / 2);
      }
      coverBufferStored = storeCoverBuffer();
      coverRendered = coverBufferStored;
    }
    // Card frame, rounded cover frame (corners of the artwork are masked to match).
    renderer.drawRoundedRect(card.x, card.y, card.width, card.height, frame, kCardRadius, true);
    renderer.maskRoundedRectOutsideCorners(boxX, boxY, gCoverWidth, kCoverH, 8);
    renderer.drawRoundedRect(boxX, boxY, gCoverWidth, kCoverH, 1, 8, true);

    const int textX = card.x + kTextInset;
    const int textW = card.width - kTextInset - kTextRight;
    const int titleFont = renderer.filenameFontId(UI_12_FONT_ID);
    const int authorFont = renderer.filenameFontId(SMALL_FONT_ID);
    const int smallH = renderer.getLineHeight(renderer.filenameFontId(SMALL_FONT_ID));
    const bool hasStats = stats != nullptr && stats->sessionCount > 0;
    const bool hasProgress = progressPercent >= 0.0f;

    const auto titleLines =
        renderer.wrappedText(titleFont, book.title.c_str(), textW, hasStats ? 2 : 3, EpdFontFamily::BOLD);
    int y = card.y + kTextTop;
    const int titleH = renderer.getLineHeight(titleFont);
    for (const auto& line : titleLines) {
      renderer.drawText(titleFont, textX, y, line.c_str(), true, EpdFontFamily::BOLD);
      y += titleH;
    }
    if (!book.author.empty()) {
      y += 8;
      const auto author = renderer.truncatedText(authorFont, book.author.c_str(), textW);
      renderer.drawText(authorFont, textX, y, author.c_str(), true);
      y += smallH;
    }
    if (hasStats) {
      // What the other themes show on the card: total time and average session.
      y += 8;
      char buf[48];
      char line[64];
      BookReadingStats::formatDuration(stats->totalReadingSeconds, buf, sizeof(buf));
      snprintf(line, sizeof(line), "%s%s", tr(STR_STATS_TOTAL_TIME), buf);
      renderer.drawText(SMALL_FONT_ID, textX, y, line, true);
      y += smallH;
      BookReadingStats::formatDuration(stats->totalReadingSeconds / stats->sessionCount, buf, sizeof(buf));
      snprintf(line, sizeof(line), "%s: %s", tr(STR_STATS_AVG_SESSION_LBL), buf);
      renderer.drawText(SMALL_FONT_ID, textX, y, line, true);
    }
    if (hasProgress) {
      constexpr int barH = 16;
      const int lineH = renderer.getLineHeight(UI_10_FONT_ID);
      const int barY = card.y + card.height - kTextBottom - barH;
      const int labelY = barY - 8 - lineH;
      char percent[16];
      snprintf(percent, sizeof(percent), "%.0f%%", progressPercent);
      renderer.drawText(UI_10_FONT_ID, textX, labelY, percent, true, EpdFontFamily::BOLD);

      char right[48] = "";
      uint32_t left = 0;
      if (progressPercent >= 99.0f || (stats != nullptr && stats->isCompleted)) {
        snprintf(right, sizeof(right), "%s", tr(STR_INSIGHTS_FINISHED));
      } else if (stats != nullptr && timeLeftSeconds(*stats, progressPercent, left)) {
        formatTimeLeft(left, right, sizeof(right));
      }
      if (right[0] != '\0') {
        const int percentW = renderer.getTextWidth(UI_10_FONT_ID, percent, EpdFontFamily::BOLD);
        const auto shown = renderer.truncatedText(UI_10_FONT_ID, right, std::max(0, textW - percentW - 12));
        renderer.drawText(UI_10_FONT_ID, textX + textW - renderer.getTextWidth(UI_10_FONT_ID, shown.c_str()), labelY,
                          shown.c_str(), true);
      }
      // Progress bar: 1 px frame, radius 8, 2 px inside it a dithered fill.
      renderer.drawRoundedRect(textX, barY, textW, barH, 1, barH / 2, true);
      const int inner = textW - 4;
      const int filled = std::clamp(static_cast<int>(progressPercent / 100.0f * inner), 0, inner);
      if (filled >= 4) renderer.fillRoundedRect(textX + 2, barY + 2, filled, barH - 4, 6, Color::LightGray);
    }
  }

  if (SETTINGS.shouldTrackReadingStats()) {
    drawTodayLine(renderer, card, card.y + kStatsLineY, globalStats);
  }
}

void InkteaTheme::drawButtonMenu(GfxRenderer& renderer, const Rect rect, const int buttonCount, const int selectedIndex,
                                 const std::function<const char*(int index)>& buttonLabel,
                                 const std::function<UIIcon(int index)>& rowIcon) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int gap = metrics.menuSpacing;
  const int maxRow = gpio.hasTouch() ? 68 : 64;  // button hints leave a little less room (board HomeV6keys)
  if (buttonCount <= 0) return;

  // Rows shrink to fit the space under the card; below the minimum the list pages instead.
  int rowH = std::clamp((rect.height - (buttonCount - 1) * gap) / buttonCount, kRowMinHeight, maxRow);
  const int pageItems = std::clamp((rect.height + gap) / (rowH + gap), 1, buttonCount);
  const int totalPages = (buttonCount + pageItems - 1) / pageItems;
  const int pageStart = (std::max(0, selectedIndex) / pageItems) * pageItems;
  int tileW = rect.width - 2 * kHomeSide;
  if (totalPages > 1) {
    const int areaH = pageItems * (rowH + gap) - gap;
    const int barH = std::max(8, areaH * pageItems / buttonCount);
    const int barY = rect.y + (areaH - barH) * (pageStart / pageItems) / (totalPages - 1);
    const int barX = rect.x + rect.width - 8;
    renderer.fillRect(barX, barY, 4, barH, true);
    tileW -= 12;
  }

  for (int i = pageStart; i < buttonCount && i < pageStart + pageItems; ++i) {
    const Rect tile{rect.x + kHomeSide, rect.y + (i - pageStart) * (rowH + gap), tileW, rowH};
    TouchRegistry::getInstance().add(buttonMenuTouchTarget(tile, rect, i == buttonCount - 1, gap), i,
                                     TouchRegistry::Item);
    renderer.drawRoundedRect(tile.x, tile.y, tile.width, tile.height,
                             selectedIndex == i && ButtonFocus::shown() ? 3 : 1, kRowRadius, true);

    int textX = tile.x + 16;
    if (rowIcon != nullptr) {
      bool small = false;
      const freeink::Icon* icon = homeIcon(rowIcon(i), small);
      if (icon != nullptr) {
        drawLucideIcon(renderer, *icon, textX + (small ? (kHomeIconSize - icon->w) / 2 : 0),
                       tile.y + (rowH - icon->h) / 2);
        textX += kHomeIconSize + 16;
      }
    }
    const char* label = buttonLabel != nullptr ? buttonLabel(i) : "";
    const int maxLabelW = std::max(0, tile.x + tile.width - 16 - 12 - 16 - textX);
    const auto shown = renderer.truncatedText(UI_12_FONT_ID, label != nullptr ? label : "", maxLabelW);
    renderer.drawText(UI_12_FONT_ID, textX, tile.y + (rowH - renderer.getLineHeight(UI_12_FONT_ID)) / 2, shown.c_str(),
                      true);
    drawChevron(renderer, tile.x + tile.width - 16 - 12, tile.y + (rowH - 20) / 2);
  }
}

void inkteaFormatTimeLeft(const uint32_t seconds, char* buf, const size_t len) { formatTimeLeft(seconds, buf, len); }
