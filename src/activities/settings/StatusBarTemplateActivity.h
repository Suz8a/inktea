#pragma once
#include <FreeInkApp.h>
#include <FreeInkUIGfxRenderer.h>

#include <atomic>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UiAppHelpers.h"
#include "util/ButtonNavigator.h"
#include "util/ReaderStatusBarConfig.h"
#include "util/StatusBarTemplateStore.h"

// Builder for one custom status bar template: add tokens and conditions from pickers, or edit the text, with a
// live preview computed from sample reading data.
class StatusBarTemplateActivity final : public Activity {
 public:
  StatusBarTemplateActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, ReaderStatusBarPosition position,
                            StatusBarTemplateStore::Column column, bool readerContext)
      : Activity("StatusBarTemplate", renderer, mappedInput),
        position(position),
        column(column),
        readerContext(readerContext),
        uiTarget(makeUiTarget(renderer)),
        app(uiTarget, uiTarget.deviceContext()) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool allowGlobalHomeSwipeGesture() const override { return !optionPopup.isActive(); }
  bool handleHomeGesture() override;

 private:
  enum Row { ROW_EDIT, ROW_ADD_TOKEN, ROW_ADD_CONDITION, ROW_LIGHT, ROW_CLEAR, ROW_COUNT };
  enum class Step : uint8_t { None, PickGroup, PickIcon, PickToken, PickConditionVar, PickOperator, EnterValue, EnterText };

  ReaderStatusBarPosition position;
  StatusBarTemplateStore::Column column;
  bool readerContext;
  ButtonNavigator buttonNavigator;
  OptionPopup optionPopup;
  int selectedIndex = 0;
  Step pending = Step::None;
  int pickedGroup = 0;
  int pickedVar = 0;
  int pickedOp = 0;
  std::string pickedValue;

  using UiApp = freeink::ui::FreeInkApp<12, 4>;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;
  freeink::ui::GfxRendererTarget uiTarget;  // Must precede app: the app holds a reference to it.
  UiApp app;
  std::atomic<bool> uiReady{false};
  freeink::ui::ListNav listNav;

  void goBack();
  void activateRow(int row);
  void runPending();
  void append(const std::string& piece);
  void editAsText();
  Rect headerRect() const;
  const char* columnLabel() const;
  static void screenBuilder(UiApp::ScreenType& screen, void* user);
  static void onRowEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiApp::ScreenType& screen);
};
