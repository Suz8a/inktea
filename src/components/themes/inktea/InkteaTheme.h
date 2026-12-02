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
  return v;
}();
}  // namespace InkteaMetrics

// The inktea UI redesign. It derives from Lyra so that every screen not yet redesigned keeps the Lyra look; only
// this class overrides the redesign hooks declared on BaseTheme.
class InkteaTheme : public LyraTheme {
 public:
  void adjustUiTokens(freeink::ui::ThemeTokens& tokens) const override;
  Rect drawPopup(const GfxRenderer& renderer, const char* message, bool preserveBackdrop = false) const override;
  bool usesIconSwitches() const override { return true; }
  bool drawEmptyState(const GfxRenderer& renderer, Rect area, const freeink::Icon* icon, const char* message,
                      const char* hint) const override;
  LookupPanelStyle lookupPanelStyle() const override;
  DrawerStyle drawerStyle() const override;
  const freeink::Icon* settingIcon(StrId id) const override;
};
