#pragma once
#include <cstdint>
#include <string>

#include "I18nKeys.h"

// Custom status bar text: "%token" values and [if:condition]...[else]...[/if] blocks (ideas from KOReader's
// Bookends). Pure and allocation-light, so it runs in the draw path and on the host.
namespace StatusBarTemplate {

struct Vars {
  // Negative or null means "not available right now"; the token shows nothing and a condition on it is false.
  int battery = -1;
  float bookPct = -1;
  float chapPct = -1;
  int pageNum = -1;  // Stable page when known, else the chapter page.
  int pageCount = -1;
  int chapPage = -1;
  int chapPages = -1;
  int32_t sessionSec = -1;
  int32_t bookReadSec = -1;
  int32_t todaySec = -1;
  const char* title = nullptr;
  const char* author = nullptr;
  const char* chapTitle = nullptr;
  const char* timeLeftBook = nullptr;
  const char* timeLeftChapter = nullptr;
  const char* clock = nullptr;
  const char* date = nullptr;
};

struct Token {
  const char* name;  // Without the leading '%'.
  StrId label;
  // Name usable in a condition ("" when the token is text only). Time values compare in minutes.
  const char* condName;
  uint8_t group;  // Index into groupLabel().
};

constexpr int GROUP_COUNT = 7;
constexpr int ICON_GROUP = 6;  // Icons are picked from their own screen, not the token list.
StrId groupLabel(int group);
int tokenCount();
const Token& token(int index);
// Condition variables, in picker order; unitLabel is "" or "%" or "min".
int conditionVarCount();
const Token& conditionVar(int index);
const char* conditionUnit(const char* condName);

// Renders a template. Unknown "%names" stay as typed. A malformed block renders as typed text.
std::string evaluate(const char* tpl, const Vars& vars);

// Value of a condition variable for the editor's sample data and for evaluation.
bool conditionValue(const char* condName, const Vars& vars, float& out);

// Sample data for the builder's live preview.
Vars sampleVars();

}  // namespace StatusBarTemplate
