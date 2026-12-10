#pragma once

#include "components/themes/lyra/LyraTheme.h"

// inktea theme metrics: Lyra with the redesign's list, popup and chrome values
// (rows 56 px + 8 px gap, radius 12; popups 2 px frame, radius 18).
namespace InkteaMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.listRowHeight = 56;
  v.listWithSubtitleRowHeight = 68;
  v.listRowGap = 8;
  v.listRowRadius = 12;
  v.listInset = 16;
  v.listSidePadding = 16;
  v.listScrollWidth = 4;
  v.tabBarAppearance = ThemeTabBarAppearance::Underline;
  v.scrollBarWidth = 4;
  v.popupMarginX = 24;
  v.popupMarginY = 12;
  v.popupFrameThickness = 2;
  v.popupCornerRadius = 18;
  v.popupTextBold = false;
  v.popupTextInverted = true;
  v.popupProgressDrawOutline = true;
  v.popupProgressFillInverted = true;
  v.popupProgressOutlineInverted = true;
  // Home v6 A: the card starts at y = 48, the stats line sits under it and the menu rows follow at y = 352.
  v.homeTopPadding = 44;
  v.homeCoverHeight = 224;
  v.homeCoverTileHeight = 290;
  v.homeMenuTopOffset = 14;
  v.menuRowHeight = 68;
  v.menuSpacing = 8;
  // Option pop-ups: 14 px padding, framed 56 px rows with an 8 px gap, title without a rule.
  v.optionPopupFramed = true;
  v.optionPopupInnerPadding = 14;
  v.optionPopupSelectionVPadding = 15;
  v.optionPopupTitleGap = 12;
  v.optionPopupDialogSideMargin = 24;
  v.optionPopupTitleSeparator = false;
  // Keyboard: 41 px keys with 6 px gaps (47 px pitch); the field is a framed box 16 px in from the edges.
  v.keyboardKeyHeight = 41;
  v.keyboardKeySpacing = 6;
  v.keyboardTextFieldWidthPercent = 87;
  return v;
}();
}  // namespace InkteaMetrics

// "3h 10m left", "45m left", "< 1 min left" (inktea wording).
void inkteaFormatTimeLeft(uint32_t seconds, char* buf, size_t len);

// The inktea UI redesign. It derives from Lyra so that every screen not yet redesigned keeps the Lyra look; only
// this class overrides the redesign hooks declared on BaseTheme.
class InkteaTheme : public LyraTheme {
 public:
  void adjustUiTokens(freeink::ui::ThemeTokens& tokens) const override;
  Rect drawPopup(const GfxRenderer& renderer, const char* message, bool preserveBackdrop = false) const override;
  // Notice card shared by drawPopup and the reader/book-action messages: white halo, 2 px black frame and a white
  // rounded card (no black boxes). `card` is the white area; noticeOuterRect adds the frame and halo.
  static Rect noticeOuterRect(const Rect& card);
  static void drawNoticeCard(const GfxRenderer& renderer, const Rect& card);
  // One-line message card at the pop-up position (the text is truncated to fit). Draws without refreshing.
  static Rect noticeMessageRect(const GfxRenderer& renderer, const char* message, std::string* visibleText = nullptr);
  static Rect drawNoticeMessage(const GfxRenderer& renderer, const char* message);
  bool usesIconSwitches() const override { return true; }
  bool groupsJapaneseReaderSettings() const override { return true; }
  bool subScreensUseOwnHeader() const override { return true; }
  bool libraryChrome() const override { return true; }
  bool hasTabbedStats() const override { return true; }
  // The boards show no rule under any header (titles are drawn by the screens, tab bars bring their own).
  bool drawsHeaderRule(bool /*hasTitle*/) const override { return false; }
  bool drawEmptyState(const GfxRenderer& renderer, Rect area, const freeink::Icon* icon, const char* message,
                      const char* hint) const override;
  bool keyboardKeyStyles(freeink::ui::StyleSet& styles) const override;
  void drawTextField(const GfxRenderer& renderer, Rect rect, int textWidth, bool cursorMode = false,
                     int contentStartX = 0, int contentWidth = 0) const override;
  LookupPanelStyle lookupPanelStyle() const override;
  DrawerStyle drawerStyle() const override;
  const freeink::Icon* settingIcon(StrId id) const override;
  bool drawSleepWallpaper(const GfxRenderer& renderer, SleepWallpaperKind kind,
                          const SleepWallpaperContext& ctx) const override;
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           const std::function<bool()>& storeCoverBuffer, const BookReadingStats* stats = nullptr,
                           float progressPercent = -1.0f, const GlobalReadingStats* globalStats = nullptr,
                           const char* currentChapterTitle = nullptr) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<const char*(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
};
