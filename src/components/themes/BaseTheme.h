#pragma once

#include <I18nKeys.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "components/OptionLabels.h"
#include "fontIds.h"
#include "util/ReaderStatusBarConfig.h"

class GfxRenderer;
namespace freeink {
struct Icon;
namespace ui {
struct ThemeTokens;
struct StyleSet;
}  // namespace ui
}  // namespace freeink
struct RecentBook;
struct BookReadingStats;
struct GlobalReadingStats;

struct Rect {
  int x;
  int y;
  int width;
  int height;

  explicit Rect(int x = 0, int y = 0, int width = 0, int height = 0) : x(x), y(y), width(width), height(height) {}
};

struct TabInfo {
  const char* label;
  bool selected;
};

struct ReaderStatusBarContent {
  // Readers share one frame's sample between bars; -1 samples locally for previews/global bars.
  int batteryPercentage = -1;
  bool outsideReader = false;
  float bookProgress = 0;
  float chapterProgress = -1;
  int chapterPage = 0;
  int chapterPageCount = 0;
  int stablePage = 0;
  int stablePageCount = 0;
  const char* bookTitle = nullptr;
  const char* chapterTitle = nullptr;
  const char* timeLeftBook = nullptr;
  const char* timeLeftChapter = nullptr;
  const char* previewClock = nullptr;
  const char* autoTurnLabel = nullptr;
  // For custom status bar templates; negative or null = unknown.
  const char* author = nullptr;
  int32_t sessionSeconds = -1;
  int32_t bookReadSeconds = -1;
  int32_t todaySeconds = -1;
  bool bookmarked = false;
  bool showProgress = true;
  bool pageCountEstimated = false;
  bool darkMode = false;
  int edgePadding = 0;
  int previewOriginY = -1;
  // Optional borrowed bounds, used only during this draw call.
  const Rect* horizontalBounds = nullptr;
};

enum class ThemeTabBarAppearance : uint8_t {
  Pill,
  BorderedText,
  // Plain labels on a bottom rule; the selected tab is bold with a thick underline (inktea).
  Underline,
};

// Geometry of the Japanese lookup panel (JapaneseLookupActivity). The defaults are the values the panel has always
// used; a theme may return different ones from BaseTheme::lookupPanelStyle().
struct LookupPanelStyle {
  int pad = 12;
  int border = 2;
  int panelRadius = 18;
  int buttonRadius = 14;
  int activeBarH = 4;
  int tabH = 40;
  int footerH = 28;
  int saveW = 52;
  int saveH = 48;
  int margin = 8;
  int chipRadius = 5;
  // inktea: a rule above the footer, a "More" label beside the triangle (tappable), the dots centred and the
  // position at the right; messages as a framed notice card in the body; a compact card when nothing is found.
  bool footerLabel = false;
  bool noticeCard = false;
  bool compactEmpty = false;
};

// Geometry of the reader drawer (EpubReaderDrawerActivity). Defaults are the existing constants.
struct DrawerStyle {
  int tabBarHeight = 58;
  int tabBarVerticalPadding = 4;
  int sideInset = 16;
  int scrollbarRightInset = 4;
  int listTopPadding = 5;
  int ruleWidth = 3;
  // Selected drawer tab: false = filled pill (today), true = bold underline.
  bool underlineTabs = false;
  // inktea: framed rows (1 px outline, radius 12) with a 24 px icon, switches drawn as dots, and the redesign's
  // drawer glyph set for the tabs.
  bool framedRows = false;
  bool rowIcons = false;
  bool iconTabs = false;
  // inktea: the Japanese tab (Japanese books only) and the One-Pass Text Smoothing row in the Text tab.
  bool extraRows = false;
};

// Which sleep wallpaper a theme is asked to draw (BaseTheme::drawSleepWallpaper).
enum class SleepWallpaperKind : uint8_t { Default, Cover, Stats, Dashboard };
struct SleepWallpaperContext;

// The Classic and Lyra-derived themes share the same status-bar artwork.
// Keep its bounds in one place so changing a theme cannot subtly shift the
// clock or battery percentage relative to the other main themes.
namespace StatusBarMetrics {
constexpr int batteryWidth = 15;
constexpr int batteryHeight = 12;
constexpr int sideInset = 12;
}  // namespace StatusBarMetrics

struct ThemeMetrics {
  int batteryWidth;
  int batteryHeight;

  int topPadding;
  int batteryBarHeight;
  int headerHeight;
  int verticalSpacing;

  int previewPadding;
  int previewHeightPercent;

  int contentSidePadding;
  int listRowHeight;
  int listWithSubtitleRowHeight;
  // FreeInkUI screens take shape from the theme and size from UIScale.
  int listRowGap;
  int listRowRadius;
  int listInset;
  int listSidePadding;
  int listSelectionStyle;
  int listScrollWidth;
  int listScrollSide;
  bool listTitleBold;
  int headerSidePadding;
  int headerUnderlineSize;
  int headerTitleAlign;
  int headerBatterySide;
  bool headerBatteryDetached;
  int menuRowHeight;
  int menuSpacing;

  int tabSpacing;
  int tabBarHeight;
  ThemeTabBarAppearance tabBarAppearance;

  int scrollBarWidth;
  int scrollBarRightOffset;

  int homeTopPadding;
  int homeCoverHeight;
  int homeCoverTileHeight;
  int homeRecentBooksCount;
  bool homeContinueReadingInMenu;
  int homeMenuTopOffset;

  int buttonHintsHeight;
  int sideButtonHintsWidth;

  int progressBarHeight;
  int progressBarMarginTop;
  int statusBarHorizontalMargin;
  int statusBarVerticalMargin;
  int keyboardKeyHeight;
  int keyboardKeySpacing;
  bool keyboardCenteredText;
  int keyboardVerticalOffset;
  int keyboardTextFieldWidthPercent;
  int keyboardWidthPercent;

  float popupTopOffsetRatio;
  int popupMarginX;
  int popupMarginY;
  int popupFrameThickness;
  int popupCornerRadius;
  bool popupTextBold;
  bool popupTextInverted;
  int popupTextBaselineOffsetY;
  int popupProgressBarHeight;
  bool popupProgressDrawOutline;
  bool popupProgressClampPercent;
  bool popupProgressFillInverted;
  bool popupProgressOutlineInverted;

  int optionPopupItemSpacing;
  int optionPopupInnerPadding;
  int optionPopupSelectionHPadding;
  int optionPopupSelectionVPadding;
  int optionPopupTitleGap;
  bool optionPopupUseSmallFont;
  bool optionPopupOptionFontBold;
  int optionPopupSelectionRadius;
  bool optionPopupSelectionLight;
  bool optionPopupDrawAllRows;
  int optionPopupDialogSideMargin;
  bool optionPopupTitleSeparator;

  int textFieldHorizontalPadding;
  int textFieldNormalThickness;
  int textFieldCursorThickness;
  int textFieldLineEndOffset;

  // Option pop-ups: framed rows, left-aligned labels and side-by-side action buttons (inktea).
  bool optionPopupFramed = false;
};

enum UIIcon {
  Folder,
  Text,
  Image,
  Book,
  BookmarkIcon,
  File,
  Recent,
  Settings,
  Transfer,
  Library,
  Opds,
  Wifi,
  Hotspot,
  Chart,
  BookCheck,
  Plugins
};

// Default theme implementation (Classic Theme)
// Additional themes can inherit from this and override methods as needed

namespace BaseMetrics {
constexpr ThemeMetrics values = {.batteryWidth = StatusBarMetrics::batteryWidth,
                                 .batteryHeight = StatusBarMetrics::batteryHeight,
                                 .topPadding = 5,
                                 .batteryBarHeight = 45,
                                 .headerHeight = 70,
                                 .verticalSpacing = 10,
                                 .previewPadding = 12,
                                 .previewHeightPercent = 30,
                                 .contentSidePadding = 20,
                                 .listRowHeight = 30,
                                 .listWithSubtitleRowHeight = 50,
                                 .listRowGap = 0,
                                 .listRowRadius = 0,
                                 .listInset = 0,
                                 .listSidePadding = 20,
                                 .listSelectionStyle = 0,
                                 .listScrollWidth = 4,
                                 .listScrollSide = 0,
                                 .listTitleBold = false,
                                 .headerSidePadding = 18,
                                 .headerUnderlineSize = 0,
                                 .headerTitleAlign = 1,
                                 .headerBatterySide = 0,
                                 .headerBatteryDetached = true,
                                 .menuRowHeight = 45,
                                 .menuSpacing = 8,
                                 .tabSpacing = 10,
                                 .tabBarHeight = 50,
                                 .tabBarAppearance = ThemeTabBarAppearance::Pill,
                                 .scrollBarWidth = 4,
                                 .scrollBarRightOffset = 5,
                                 .homeTopPadding = 40,
                                 .homeCoverHeight = 370,
                                 .homeCoverTileHeight = 370,
                                 .homeRecentBooksCount = 1,
                                 .homeContinueReadingInMenu = false,
                                 .homeMenuTopOffset = 10,
                                 .buttonHintsHeight = 40,
                                 .sideButtonHintsWidth = 30,
                                 .progressBarHeight = 16,
                                 .progressBarMarginTop = 1,
                                 .statusBarHorizontalMargin = 5,
                                 .statusBarVerticalMargin = 19,
                                 .keyboardKeyHeight = 56,
                                 .keyboardKeySpacing = 0,
                                 .keyboardCenteredText = false,
                                 .keyboardVerticalOffset = -13,
                                 .keyboardTextFieldWidthPercent = 85,
                                 .keyboardWidthPercent = 94,
                                 .popupTopOffsetRatio = 0.075f,
                                 .popupMarginX = 15,
                                 .popupMarginY = 15,
                                 .popupFrameThickness = 2,
                                 .popupCornerRadius = 0,
                                 .popupTextBold = true,
                                 .popupTextInverted = true,
                                 .popupTextBaselineOffsetY = -2,
                                 .popupProgressBarHeight = 4,
                                 .popupProgressDrawOutline = false,
                                 .popupProgressClampPercent = false,
                                 .popupProgressFillInverted = true,
                                 .popupProgressOutlineInverted = true,
                                 .optionPopupItemSpacing = 6,
                                 .optionPopupInnerPadding = 16,
                                 .optionPopupSelectionHPadding = 8,
                                 .optionPopupSelectionVPadding = 4,
                                 .optionPopupTitleGap = 10,
                                 .optionPopupUseSmallFont = true,
                                 .optionPopupOptionFontBold = true,
                                 .optionPopupSelectionRadius = 0,
                                 .optionPopupSelectionLight = false,
                                 .optionPopupDrawAllRows = false,
                                 .optionPopupDialogSideMargin = 20,
                                 .optionPopupTitleSeparator = true,
                                 .textFieldHorizontalPadding = 6,
                                 .textFieldNormalThickness = 1,
                                 .textFieldCursorThickness = 3,
                                 .textFieldLineEndOffset = 0};
}

class BaseTheme {
 public:
  virtual ~BaseTheme() = default;

  // Component drawing methods
  static void drawProgressBar(const GfxRenderer& renderer, Rect rect, size_t current, size_t total);
  void drawBatteryLeft(const GfxRenderer& renderer, Rect rect, uint16_t percentage, bool showPercentage = true,
                       bool foregroundBlack = true,
                       int fontId = SMALL_FONT_ID) const;  // Left aligned (reader mode)
  void drawBatteryRight(const GfxRenderer& renderer, Rect rect, uint16_t percentage, bool showPercentage = true,
                        bool foregroundBlack = true,
                        int fontId = SMALL_FONT_ID) const;  // Right aligned (UI headers)
  virtual void fillBatteryIcon(const GfxRenderer& renderer, Rect rect, uint16_t percentage,
                               bool foregroundBlack = true) const;
  // Button hint labels use three states: non-empty labels draw an active hint,
  // an empty string clears an inactive slot, and nullptr preserves the existing
  // background without drawing or registering a target.
  virtual void drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                               const char* btn4, bool allowInvertedText = false) const;
  virtual void drawSideButtonHints(const GfxRenderer& renderer, const char* topBtn, const char* bottomBtn) const;
  virtual int getMenuRowHeight(const GfxRenderer& renderer) const;
  virtual int getListRowStep(bool hasSubtitle, int rowHeightScale = 1) const;
  virtual int getListPageItems(int contentHeight, bool hasSubtitle, int rowHeightScale = 1) const;
  virtual void drawList(const GfxRenderer& renderer, Rect rect, int itemCount, int selectedIndex,
                        const std::function<std::string(int index)>& rowTitle,
                        const std::function<std::string(int index)>& rowSubtitle = nullptr,
                        const std::function<UIIcon(int index)>& rowIcon = nullptr,
                        const std::function<std::string(int index)>& rowValue = nullptr, bool highlightValue = false,
                        const std::function<bool(int index)>& rowDimmed = nullptr,
                        const std::function<bool(int index)>& isHeader = nullptr, int rowHeightScale = 1,
                        bool showSelection = true) const;
  virtual void drawHeader(const GfxRenderer& renderer, Rect rect, const char* title, const char* subtitle = nullptr,
                          bool readerContext = false, bool showStatus = true, bool filenameTitle = false) const;
  virtual void drawSubHeader(const GfxRenderer& renderer, Rect rect, const char* label,
                             const char* rightLabel = nullptr) const;
  virtual void drawTabBar(const GfxRenderer& renderer, Rect rect, const std::vector<TabInfo>& tabs,
                          bool selected) const;
  virtual bool tabIndexFromPoint(const GfxRenderer& renderer, Rect rect, const std::vector<TabInfo>& tabs, int x, int y,
                                 int& index) const;
  virtual void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                                   int selectorIndex, bool& coverRendered, bool& coverBufferStored,
                                   bool& bufferRestored, const std::function<bool()>& storeCoverBuffer,
                                   const BookReadingStats* stats = nullptr, float progressPercent = -1.0f,
                                   const GlobalReadingStats* globalStats = nullptr,
                                   const char* currentChapterTitle = nullptr) const;
  virtual void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                              const std::function<const char*(int index)>& buttonLabel,
                              const std::function<UIIcon(int index)>& rowIcon) const;
  // With preserveBackdrop, leave the popup on the display but restore the backing
  // pixels for the next redraw. An empty rect means preservation failed and the
  // popup was skipped. Caller must own RenderLock.
  virtual Rect drawPopup(const GfxRenderer& renderer, const char* message, bool preserveBackdrop = false) const;
  virtual void drawOptionPopup(const GfxRenderer& renderer, const char* title, OptionLabels options, int selectedIndex,
                               bool showConfirmationFooter = false, const char* cancelLabel = nullptr,
                               const char* saveLabel = nullptr, bool saveFocused = false, int primaryOptionIndex = -1,
                               const char* noteLabel = nullptr, const char* noteBody = nullptr,
                               int firstOptionIndex = -1, const char* secondNoteLabel = nullptr,
                               const char* secondNoteBody = nullptr, int currentOptionIndex = -1,
                               bool focusVisible = true) const;
  virtual void fillPopupProgress(const GfxRenderer& renderer, const Rect& layout, const int progress) const;
  // title is borrowed and must stay alive for the call; pass nullptr or "" for none.
  virtual void drawReaderStatusBar(const GfxRenderer& renderer, ReaderStatusBarPosition position,
                                   const ReaderStatusBarContent& content,
                                   const ReaderStatusBarConfig* overrideConfig = nullptr) const;
  void drawDisplayStatusBar(const GfxRenderer& renderer, int topY, const Rect* horizontalBounds = nullptr) const;
#ifdef SIMULATOR
  // Smoke-test hook: origin Y of the latest drawDisplayStatusBar call (-1 if none since the last take).
  static int takeLastDisplayStatusBarOriginY();
#endif
  virtual void drawHelpText(const GfxRenderer& renderer, Rect rect, const char* label) const;
  virtual void drawTextField(const GfxRenderer& renderer, Rect rect, const int textWidth, bool cursorMode = false,
                             int contentStartX = 0, int contentWidth = 0) const;
  // ---- Redesign hooks. Every default below is today's behavior; only InkteaTheme overrides them. ----
  // Last step of uiThemeTokens(): a theme may reshape the FreeInkUI tokens (row height, radii, styles).
  virtual void adjustUiTokens(freeink::ui::ThemeTokens&) const {}
  // True: toggle rows show a hollow/filled dot switch bitmap instead of the SDK's filled track.
  virtual bool usesIconSwitches() const { return false; }
  // Draws a centered empty-state block (icon, bold message, optional hint) and returns true; false = not handled,
  // the caller draws its legacy text. icon may be null.
  virtual bool drawEmptyState(const GfxRenderer&, Rect, const freeink::Icon*, const char* /*message*/,
                              const char* /*hint*/) const {
    return false;
  }
  // True: the keyboard draws outlined keys on white (no gray panel); fills styles with the key look.
  virtual bool keyboardKeyStyles(freeink::ui::StyleSet&) const { return false; }
  virtual LookupPanelStyle lookupPanelStyle() const { return LookupPanelStyle{}; }
  virtual DrawerStyle drawerStyle() const { return DrawerStyle{}; }
  // Icon drawn left of a settings row label; nullptr = no icon (today).
  virtual const freeink::Icon* settingIcon(StrId) const { return nullptr; }
  // True: list rows may end in a status icon (downloaded, saved, encrypted) instead of text marks.
  virtual bool drawListStatusIcons() const { return false; }
  // Draws a sleep wallpaper itself and returns true; false = the caller draws its legacy wallpaper.
  virtual bool drawSleepWallpaper(const GfxRenderer&, SleepWallpaperKind, const SleepWallpaperContext&) const {
    return false;
  }
  // True: Settings > Reader shows the Japanese options in their own sub-screen.
  virtual bool groupsJapaneseReaderSettings() const { return false; }
  // True: a sub-screen (a Settings submenu) shows its own name in the header and no category tab bar.
  virtual bool subScreensUseOwnHeader() const { return false; }
  // True: Reading Stats is a tabbed screen (Book, Habits, Totals, Library, Japanese).
  virtual bool hasTabbedStats() const { return false; }
  // True: the Library header uses the redesigned sort row and direction button.
  virtual bool libraryChrome() const { return false; }
  // False: the header band draws no bottom rule (a header without a title, as on the inktea Home and Settings, whose
  // title is drawn separately).
  virtual bool drawsHeaderRule(bool /*hasTitle*/) const { return true; }
  virtual bool showsFileIcons() const { return false; }
  virtual bool usesCompactFileBrowserRows() const { return false; }
  virtual int compactFileBrowserRowHeight(const GfxRenderer&) const { return BaseMetrics::values.listRowHeight; }
  virtual void drawCarouselBorder(GfxRenderer& renderer, Rect coverRect, const std::vector<RecentBook>& recentBooks,
                                  int centerIdx, bool inCarouselRow) const {}

  // Shared constants and helpers for battery drawing (used by all themes)
  static constexpr int batteryPercentSpacing = 4;
  static Rect buttonMenuTouchTarget(Rect rowRect, Rect menuRect, bool isLastItem, int rowSpacing);
  static void drawBatteryOutline(const GfxRenderer& renderer, int x, int y, int battWidth, int rectHeight,
                                 bool foregroundBlack = true);
  static void drawBatteryLightningBolt(const GfxRenderer& renderer, int boltX, int boltY, bool foregroundBlack = false);
};
