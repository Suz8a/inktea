#include "InkteaTheme.h"

#include <FreeInkUI.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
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
    {StrId::STR_UI_THEME, &icon_ik_ui_theme_24},
    {StrId::STR_UI_SCALE, &icon_ik_ui_scale_24},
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

Rect InkteaTheme::drawPopup(const GfxRenderer& renderer, const char* message, const bool preserveBackdrop) const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int marginX = metrics.popupMarginX;
  const int marginY = metrics.popupMarginY;
  const int frame = metrics.popupFrameThickness;
  const int radius = metrics.popupCornerRadius;
  const int outer = frame + kPopupHalo;
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const auto visible = renderer.truncatedText(UI_12_FONT_ID, message, std::max(0, safe.width - 2 * (marginX + outer)));
  const int textWidth = renderer.getTextWidth(UI_12_FONT_ID, visible.c_str());
  const int textHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int w = textWidth + marginX * 2;
  const int h = textHeight + marginY * 2;
  const int x = safe.x + (safe.width - w) / 2;
  const int y = std::clamp(safe.y + static_cast<int>(safe.height * metrics.popupTopOffsetRatio), safe.y + outer,
                           safe.y + safe.height - h - outer);

  const int backupX = x - outer;
  const int backupY = y - outer;
  const int backupW = w + outer * 2;
  const int backupH = h + outer * 2;
  // Only the popup rectangle (halo included) is retained, briefly, rather than another framebuffer.
  std::unique_ptr<uint8_t[]> backdrop;
  if (preserveBackdrop) {
    const size_t bytes = renderer.getRegionByteSize(backupX, backupY, backupW, backupH);
    if (bytes != 0) backdrop = makeUniqueNoThrow<uint8_t[]>(bytes);
    if (!backdrop || !renderer.copyRegionToBuffer(backupX, backupY, backupW, backupH, backdrop.get(), bytes)) {
      LOG_ERR("GUI", "Unable to preserve popup backdrop");
      return Rect{};
    }
  }

  // White halo, black frame, white card: no gray or dark backdrop.
  renderer.fillRoundedRect(backupX, backupY, backupW, backupH, radius + outer, Color::White);
  renderer.fillRoundedRect(x - frame, y - frame, w + frame * 2, h + frame * 2, radius + frame, Color::Black);
  renderer.fillRoundedRect(x, y, w, h, radius, Color::White);

  const int textX = x + (w - textWidth) / 2;
  const int textY = y + marginY + metrics.popupTextBaselineOffsetY;
  renderer.drawText(UI_12_FONT_ID, textX, textY, visible.c_str(), true);
  renderer.displayBuffer();
  if (backdrop) {
    renderer.copyBufferToRegion(backupX, backupY, backupW, backupH, backdrop.get(),
                                renderer.getRegionByteSize(backupX, backupY, backupW, backupH));
  }
  return Rect{x, y, w, h};
}

bool InkteaTheme::drawEmptyState(const GfxRenderer& renderer, const Rect area, const freeink::Icon* icon,
                                 const char* message, const char* hint) const {
  if (message == nullptr || message[0] == '\0') return false;
  const bool hasHint = hint != nullptr && hint[0] != '\0';
  const int messageH = renderer.getLineHeight(UI_12_FONT_ID);
  const int hintH = hasHint ? renderer.getLineHeight(UI_10_FONT_ID) : 0;
  const int iconH = icon != nullptr ? icon->h : 0;
  const int total = iconH + (iconH > 0 ? kEmptyIconGap : 0) + messageH + (hasHint ? kEmptyHintGap + hintH : 0);
  int y = area.y + std::max(0, (area.height - total) / 2);
  if (icon != nullptr) {
    drawLucideIcon(renderer, *icon, area.x + (area.width - icon->w) / 2, y);
    y += iconH + kEmptyIconGap;
  }
  const int maxWidth = std::max(0, area.width - 2 * 24);
  const auto shownMessage = renderer.truncatedText(UI_12_FONT_ID, message, maxWidth, EpdFontFamily::BOLD);
  renderer.drawText(
      UI_12_FONT_ID,
      area.x + (area.width - renderer.getTextWidth(UI_12_FONT_ID, shownMessage.c_str(), EpdFontFamily::BOLD)) / 2, y,
      shownMessage.c_str(), true, EpdFontFamily::BOLD);
  if (hasHint) {
    y += messageH + kEmptyHintGap;
    const auto shownHint = renderer.truncatedText(UI_10_FONT_ID, hint, maxWidth);
    renderer.drawText(UI_10_FONT_ID,
                      area.x + (area.width - renderer.getTextWidth(UI_10_FONT_ID, shownHint.c_str())) / 2, y,
                      shownHint.c_str(), true);
  }
  return true;
}

LookupPanelStyle InkteaTheme::lookupPanelStyle() const {
  LookupPanelStyle style;
  style.tabH = 44;
  style.footerH = 44;
  style.saveW = 56;
  style.saveH = 48;
  return style;
}

DrawerStyle InkteaTheme::drawerStyle() const {
  DrawerStyle style;
  style.underlineTabs = true;
  return style;
}

const freeink::Icon* InkteaTheme::settingIcon(const StrId id) const {
  for (const auto& entry : kSettingIcons) {
    if (entry.id == id) return entry.icon;
  }
  return nullptr;
}
