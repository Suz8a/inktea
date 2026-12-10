#include "StatusBarTemplateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdlib>

#include "MappedInputManager.h"
#include "activities/settings/StatusBarIconPickerActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/StatusBarIcons.h"
#include "util/StatusBarTemplate.h"

namespace fui = freeink::ui;
namespace SBT = StatusBarTemplate;

namespace {
constexpr const char* kOperators[] = {"<", "<=", "=", "!=", ">=", ">"};
constexpr int kOperatorCount = sizeof(kOperators) / sizeof(kOperators[0]);
}  // namespace

void StatusBarTemplateActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  pending = Step::None;
  listNav.reset();
  uiReady = false;
  applySharedUiTheme(app, uiTarget);
  app.on(ACTION_ROW, &StatusBarTemplateActivity::onRowEvent, this);
  app.setScreen(&StatusBarTemplateActivity::screenBuilder, this);
  requestUpdate();
}

void StatusBarTemplateActivity::onExit() { Activity::onExit(); }

bool StatusBarTemplateActivity::handleHomeGesture() {
  if (mappedInput.wasBottomEdgeUpSwipe()) {
    onGoHome();
  } else {
    goBack();
  }
  return true;
}

void StatusBarTemplateActivity::goBack() { finishAfterBackPress(); }

const char* StatusBarTemplateActivity::columnLabel() const {
  return column == StatusBarTemplateStore::Left     ? tr(STR_SB_LEFT)
         : column == StatusBarTemplateStore::Center ? tr(STR_SB_CENTER)
                                                    : tr(STR_SB_RIGHT);
}

Rect StatusBarTemplateActivity::headerRect() const {
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  return TouchHeaderBackButton::headerRect(renderer, mappedInput, safe);
}

void StatusBarTemplateActivity::append(const std::string& piece) {
  std::string text = STATUS_BAR_TEMPLATES.get(position, column);
  if (text.size() + piece.size() > StatusBarTemplateStore::kMaxLength) return;
  STATUS_BAR_TEMPLATES.set(position, column, text + piece);
}

void StatusBarTemplateActivity::editAsText() {
  startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SB_EDIT_TEXT),
                                                                 STATUS_BAR_TEMPLATES.get(position, column),
                                                                 StatusBarTemplateStore::kMaxLength, InputType::Text),
                         [this](const ActivityResult& result) {
                           if (!result.isCancelled) {
                             STATUS_BAR_TEMPLATES.set(position, column, std::get<KeyboardResult>(result.data).text);
                           }
                           requestUpdate();
                         });
}

void StatusBarTemplateActivity::activateRow(const int row) {
  switch (row) {
    case ROW_EDIT:
      editAsText();
      break;
    case ROW_ADD_TOKEN:
      pending = Step::PickGroup;
      break;
    case ROW_ADD_CONDITION:
      pending = Step::PickConditionVar;
      break;
    case ROW_LIGHT: {
      // Wrap the whole template in [light]...[/light], or take the wrapper off again.
      std::string text = STATUS_BAR_TEMPLATES.get(position, column);
      constexpr char open[] = "[light]";
      constexpr char close[] = "[/light]";
      const size_t openLen = sizeof(open) - 1;
      const size_t closeLen = sizeof(close) - 1;
      if (text.size() >= openLen + closeLen && text.compare(0, openLen, open) == 0 &&
          text.compare(text.size() - closeLen, closeLen, close) == 0) {
        text = text.substr(openLen, text.size() - openLen - closeLen);
      } else if (!text.empty() && text.size() + openLen + closeLen <= StatusBarTemplateStore::kMaxLength) {
        text = open + text + close;
      }
      STATUS_BAR_TEMPLATES.set(position, column, text);
      break;
    }
    case ROW_CLEAR:
      STATUS_BAR_TEMPLATES.set(position, column, "");
      break;
    default:
      break;
  }
  requestUpdate();
}

// Pickers chain one after another; each runs from loop() once the previous popup has closed.
void StatusBarTemplateActivity::runPending() {
  const Step step = pending;
  pending = Step::None;
  switch (step) {
    case Step::PickGroup: {
      std::vector<std::string> groups;
      for (int g = 0; g < SBT::GROUP_COUNT; ++g) groups.emplace_back(I18N.get(SBT::groupLabel(g)));
      optionPopup.show(StrId::STR_SB_ADD_TOKEN, groups, 0, [this](const int selected) {
        pickedGroup = selected;
        pending = selected == SBT::ICON_GROUP ? Step::PickIcon : Step::PickToken;
        requestUpdate();
      });
      break;
    }
    case Step::PickIcon:
      startActivityForResult(std::make_unique<StatusBarIconPickerActivity>(renderer, mappedInput, readerContext),
                             [this](const ActivityResult& result) {
                               if (!result.isCancelled) {
                                 const int id = std::get<OptionSelectionResult>(result.data).index;
                                 append(std::string("%") + StatusBarIcons::tokenName(id));
                               }
                               requestUpdate();
                             });
      break;
    case Step::PickToken: {
      std::vector<std::string> labels;
      std::vector<int> indexes;
      for (int i = 0; i < SBT::tokenCount(); ++i) {
        if (SBT::token(i).group != pickedGroup) continue;
        labels.emplace_back(I18N.get(SBT::token(i).label));
        indexes.push_back(i);
      }
      optionPopup.show(StrId::STR_SB_ADD_TOKEN, labels, 0, [this, indexes](const int selected) {
        if (selected >= 0 && selected < static_cast<int>(indexes.size())) {
          append(std::string("%") + SBT::token(indexes[selected]).name);
        }
        requestUpdate();
      });
      break;
    }
    case Step::PickConditionVar: {
      std::vector<std::string> labels;
      for (int i = 0; i < SBT::conditionVarCount(); ++i) labels.emplace_back(I18N.get(SBT::conditionVar(i).label));
      optionPopup.show(StrId::STR_SB_CONDITION, labels, 0, [this](const int selected) {
        pickedVar = selected;
        pending = Step::PickOperator;
        requestUpdate();
      });
      break;
    }
    case Step::PickOperator: {
      std::vector<std::string> ops(kOperators, kOperators + kOperatorCount);
      optionPopup.show(StrId::STR_SB_COMPARE, ops, 0, [this](const int selected) {
        pickedOp = selected;
        pending = Step::EnterValue;
        requestUpdate();
      });
      break;
    }
    case Step::EnterValue: {
      const std::string unit = SBT::conditionUnit(SBT::conditionVar(pickedVar).condName);
      const std::string title = std::string(tr(STR_SB_VALUE)) + (unit.empty() ? "" : " (" + unit + ")");
      startActivityForResult(
          std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, title, "20", 6, InputType::Text),
          [this](const ActivityResult& result) {
            if (!result.isCancelled) {
              // Keep digits and one decimal point only, so the condition stays well formed.
              pickedValue.clear();
              for (const char c : std::get<KeyboardResult>(result.data).text) {
                if ((c >= '0' && c <= '9') || (c == '.' && pickedValue.find('.') == std::string::npos))
                  pickedValue += c;
              }
              if (pickedValue.empty()) pickedValue = "0";
              pending = Step::EnterText;
            }
            requestUpdate();
          });
      break;
    }
    case Step::EnterText:
      startActivityForResult(std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_SB_TEXT_TO_SHOW), "",
                                                                     60, InputType::Text),
                             [this](const ActivityResult& result) {
                               if (!result.isCancelled) {
                                 append(std::string("[if:") + SBT::conditionVar(pickedVar).condName +
                                        kOperators[pickedOp] + pickedValue + "]" +
                                        std::get<KeyboardResult>(result.data).text + "[/if]");
                               }
                               requestUpdate();
                             });
      break;
    default:
      break;
  }
  requestUpdate();
}

void StatusBarTemplateActivity::loop() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (pending != Step::None && !optionPopup.isActive()) {
    runPending();
    return;
  }
  if (TouchHeaderBackButton::wasTapped(mappedInput, headerRect())) {
    goBack();
    return;
  }
  if (uiReady) {
    const fui::InputSnapshot snap = touchSnapshotFrom(mappedInput);
    if (snap.touchPressed || snap.touchReleased) {
      const auto event = app.route(snap);
      if (app.invalidated()) requestUpdate();
      if (event) return;
    }
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    goBack();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateRow(selectedIndex);
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, ROW_COUNT);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, ROW_COUNT);
    requestUpdate();
  });
}

void StatusBarTemplateActivity::screenBuilder(UiApp::ScreenType& screen, void* user) {
  static_cast<StatusBarTemplateActivity*>(user)->buildScreen(screen);
}

void StatusBarTemplateActivity::onRowEvent(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<StatusBarTemplateActivity*>(user);
  if (self->optionPopup.isActive() || event.value < 0 || event.value >= ROW_COUNT) return;
  self->selectedIndex = event.value;
  self->app.clearTapFlash();
  self->activateRow(event.value);
}

void StatusBarTemplateActivity::buildScreen(UiApp::ScreenType& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const Rect header = headerRect();
  const int contentTop = header.y + header.height + metrics.verticalSpacing;
  const int contentHeight =
      pageHeight - contentTop - UITheme::getButtonHintsReserve(renderer) - metrics.verticalSpacing;
  setUiContentMargin(screen, renderer,
                     fui::Insets{static_cast<int16_t>(contentTop), 0,
                                 static_cast<int16_t>(pageHeight - (contentTop + contentHeight)), 0});
  (void)pageWidth;

  const std::string& tpl = STATUS_BAR_TEMPLATES.get(position, column);
  std::string heading =
      std::string(position == ReaderStatusBarPosition::Top ? tr(STR_TOP_STATUS_BAR) : tr(STR_BOTTOM_STATUS_BAR)) +
      " - " + columnLabel();
  std::vector<fui::ListItem> items(ROW_COUNT);
  for (int i = 0; i < ROW_COUNT; ++i) items[i].actionValue = static_cast<int16_t>(i);
  items[ROW_EDIT].label = tr(STR_SB_EDIT_TEXT);
  std::string shownTemplate = tpl.empty() ? std::string(tr(STR_SB_DEFAULT)) : tpl;
  if (shownTemplate.size() > 14) shownTemplate = shownTemplate.substr(0, 13) + "...";
  items[ROW_EDIT].value = shownTemplate.c_str();
  items[ROW_EDIT].sectionHeading = heading.c_str();
  items[ROW_ADD_TOKEN].label = tr(STR_SB_ADD_TOKEN);
  items[ROW_ADD_CONDITION].label = tr(STR_SB_ADD_CONDITION);
  items[ROW_LIGHT].label = tr(STR_SB_LIGHT_TEXT);
  items[ROW_LIGHT].value = tpl.compare(0, 7, "[light]") == 0 ? tr(STR_ON) : tr(STR_OFF);
  items[ROW_CLEAR].label = tr(STR_CLEAR_BUTTON);

  fui::ListProps props;
  props.items = items.data();
  props.count = static_cast<uint16_t>(items.size());
  props.selectedIndex = static_cast<int16_t>(selectedIndex);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.valueInset = 8;
  props.labelText = screen.theme().bodyText;
  props.labelText.maxLines = 2;
  props.headerText = screen.theme().smallText;
  props.headerText.bold = true;
  configureUiList(props, screen.theme(), screen.body());
  props.topIndex = 0;
  if (listNav.selected.load() != selectedIndex) listNav.requestSelection(selectedIndex);
  listNav.top = 0;
  screen.syncListViewport(listNav, props, ROW_COUNT);
  screen.list(props);
}

void StatusBarTemplateActivity::render(RenderLock&&) {
  if (optionPopup.processRender(renderer, mappedInput)) return;
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  const Rect header = headerRect();
  const char* title = tr(STR_SB_CUSTOM_TEXT);
  uiReady = false;
  for (int pass = 0; pass < 8; ++pass) {
    renderer.clearScreen();
    if (mappedInput.hasTouchHardware()) {
      TouchHeaderBackButton::draw(renderer, uiTarget, header, title, readerContext, 0, nullptr,
                                  TouchHeaderBackButton::TITLE_VERTICAL_OFFSET, false);
    } else {
      GUI.drawHeader(renderer, header, title, nullptr, readerContext, false);
    }
    renderUiApp(app, uiTarget);
    if (!listNav.consumeRebuildNeeded()) break;
  }
  uiReady = true;
  {
    // Live preview: the template on sample data, with its icons drawn.
    const auto& metrics = UITheme::getInstance().getMetrics();
    const std::string& tpl = STATUS_BAR_TEMPLATES.get(position, column);
    const std::string sample = tpl.empty() ? std::string() : SBT::evaluate(tpl.c_str(), SBT::sampleVars());
    const int pad = metrics.contentSidePadding;
    const int boxH = renderer.getLineHeight(UI_10_FONT_ID) * 2 + 24;
    const int boxY =
        renderer.getScreenHeight() - UITheme::getButtonHintsReserve(renderer) - boxH - metrics.verticalSpacing;
    renderer.drawRoundedRect(pad, boxY, renderer.getScreenWidth() - 2 * pad, boxH, 1, 12, true);
    renderer.drawText(UI_10_FONT_ID, pad + 12, boxY + 8, tr(STR_SB_PREVIEW));
    const int textY = boxY + 8 + renderer.getLineHeight(UI_10_FONT_ID) + 4;
    if (!sample.empty()) {
      StatusBarIcons::drawSegments(renderer, UI_10_FONT_ID, pad + 12, textY, sample.c_str());
    }
  }
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, true);
  renderer.displayBuffer();
}
