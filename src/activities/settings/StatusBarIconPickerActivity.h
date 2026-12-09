#pragma once
#include "activities/Activity.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

// Grid of the status bar icons, each drawn at its real shape so the choice can be previewed. Returns the icon id
// as an OptionSelectionResult.
class StatusBarIconPickerActivity final : public Activity {
 public:
  StatusBarIconPickerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool readerContext)
      : Activity("StatusBarIconPicker", renderer, mappedInput), readerContext(readerContext) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int COLUMNS = 2;
  bool readerContext;
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;

  Rect headerRect() const;
  Rect cellRect(int index) const;
  void choose(int index);
  void cancel();
};
