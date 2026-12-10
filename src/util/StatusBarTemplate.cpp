#include "StatusBarTemplate.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "StatusBarIcons.h"

namespace StatusBarTemplate {
namespace {

// group: 0 Book, 1 Pages, 2 Progress, 3 Time, 4 Clock, 5 Device
const Token kTokens[] = {
    {"title", StrId::STR_SB_TOKEN_BOOK_TITLE, "", 0},
    {"author", StrId::STR_SB_TOKEN_AUTHOR, "", 0},
    {"chap_title", StrId::STR_SB_TOKEN_CHAPTER_TITLE, "", 0},
    {"page_num", StrId::STR_SB_TOKEN_PAGE_NUMBER, "page_num", 1},
    {"page_count", StrId::STR_SB_TOKEN_PAGE_COUNT, "page_count", 1},
    {"chap_page", StrId::STR_SB_TOKEN_CHAPTER_PAGE, "chap_page", 1},
    {"chap_pages", StrId::STR_SB_TOKEN_CHAPTER_PAGES, "chap_pages", 1},
    {"book_pct", StrId::STR_SB_TOKEN_BOOK_PROGRESS, "book_pct", 2},
    {"chap_pct", StrId::STR_SB_TOKEN_CHAPTER_PROGRESS, "chap_pct", 2},
    {"book_read_time", StrId::STR_SB_TOKEN_BOOK_READ_TIME, "book_min", 3},
    {"session_time", StrId::STR_SB_TOKEN_SESSION_TIME, "session_min", 3},
    {"time_today", StrId::STR_SB_TOKEN_TIME_TODAY, "today_min", 3},
    {"book_time_left", StrId::STR_SB_TOKEN_BOOK_TIME_LEFT, "", 3},
    {"chap_time_left", StrId::STR_SB_TOKEN_CHAPTER_TIME_LEFT, "", 3},
    {"time", StrId::STR_STATUS_BAR_CLOCK, "", 4},
    {"date", StrId::STR_DATE, "", 4},
    {"batt", StrId::STR_BATTERY, "batt", 5},
};
constexpr int kTokenCount = sizeof(kTokens) / sizeof(kTokens[0]);

const StrId kGroups[GROUP_COUNT] = {StrId::STR_BOOK,          StrId::STR_SB_GROUP_PAGES, StrId::STR_SB_GROUP_PROGRESS,
                                    StrId::STR_SB_GROUP_TIME, StrId::STR_SB_GROUP_CLOCK, StrId::STR_SB_GROUP_DEVICE,
                                    StrId::STR_SB_GROUP_ICONS};

bool isNameChar(const char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }

void formatDuration(int32_t seconds, char* out, const size_t len) {
  const int32_t minutes = seconds / 60;
  if (minutes >= 60) {
    snprintf(out, len, "%dh %02dm", static_cast<int>(minutes / 60), static_cast<int>(minutes % 60));
  } else {
    snprintf(out, len, "%dm", static_cast<int>(minutes));
  }
}

// Appends the token's text; returns false for an unknown name.
bool appendToken(const char* name, const size_t len, const Vars& v, std::string& out) {
  char buf[48];
  const auto is = [&](const char* n) { return strlen(n) == len && strncmp(n, name, len) == 0; };
  const auto text = [&](const char* s) {
    if (s) out += s;
    return true;
  };
  const auto number = [&](const int n) {
    if (n >= 0) out += std::to_string(n);
    return true;
  };
  const auto percent = [&](const float p) {
    if (p >= 0) {
      snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(p + 0.5f));
      out += buf;
    }
    return true;
  };
  const auto duration = [&](const int32_t s) {
    if (s >= 0) {
      formatDuration(s, buf, sizeof(buf));
      out += buf;
    }
    return true;
  };
  if (len > 2 && name[0] == 'i' && name[1] == '_') {
    const int icon = StatusBarIcons::idForToken(name, len);
    if (icon < 0) return false;
    out += StatusBarIcons::ICON_MARKER;
    out += static_cast<char>('A' + icon);
    return true;
  }
  if (is("title")) return text(v.title);
  if (is("author")) return text(v.author);
  if (is("chap_title")) return text(v.chapTitle);
  if (is("page_num")) return number(v.pageNum);
  if (is("page_count")) return number(v.pageCount);
  if (is("chap_page")) return number(v.chapPage);
  if (is("chap_pages")) return number(v.chapPages);
  if (is("book_pct")) return percent(v.bookPct);
  if (is("chap_pct")) return percent(v.chapPct);
  if (is("book_read_time")) return duration(v.bookReadSec);
  if (is("session_time")) return duration(v.sessionSec);
  if (is("time_today")) return duration(v.todaySec);
  if (is("book_time_left")) return text(v.timeLeftBook);
  if (is("chap_time_left")) return text(v.timeLeftChapter);
  if (is("time")) return text(v.clock);
  if (is("date")) return text(v.date);
  if (is("batt")) {
    if (v.battery >= 0) {
      snprintf(buf, sizeof(buf), "%d%%", v.battery);
      out += buf;
    }
    return true;
  }
  return false;
}

// --- Conditions: or > and > not > "name [op number]" -------------------------------------------------------
struct CondParser {
  const char* p;
  const char* end;
  const Vars& vars;
  bool ok = true;

  void skip() {
    while (p < end && *p == ' ') ++p;
  }
  bool word(const char* w) {
    skip();
    const size_t n = strlen(w);
    if (static_cast<size_t>(end - p) >= n && strncmp(p, w, n) == 0 && (p + n == end || !isNameChar(p[n]))) {
      p += n;
      return true;
    }
    return false;
  }
  bool parseOr() {
    bool value = parseAnd();
    while (ok && word("or")) {
      const bool rhs = parseAnd();
      value = value || rhs;
    }
    return value;
  }
  bool parseAnd() {
    bool value = parseNot();
    while (ok && word("and")) {
      const bool rhs = parseNot();
      value = value && rhs;
    }
    return value;
  }
  bool parseNot() {
    if (word("not")) return !parseNot();
    return parseCompare();
  }
  bool parseCompare() {
    skip();
    const char* start = p;
    while (p < end && isNameChar(*p)) ++p;
    if (p == start) {
      ok = false;
      return false;
    }
    char name[24];
    const size_t len = static_cast<size_t>(p - start);
    if (len >= sizeof(name)) {
      ok = false;
      return false;
    }
    memcpy(name, start, len);
    name[len] = '\0';
    float value = 0;
    const bool known = conditionValue(name, vars, value);
    // Operator.
    skip();
    int op = 0;  // 1 <, 2 <=, 3 =, 4 !=, 5 >=, 6 >
    if (p < end) {
      if (p[0] == '<' && p + 1 < end && p[1] == '=') {
        op = 2;
        p += 2;
      } else if (p[0] == '>' && p + 1 < end && p[1] == '=') {
        op = 5;
        p += 2;
      } else if (p[0] == '!' && p + 1 < end && p[1] == '=') {
        op = 4;
        p += 2;
      } else if (p[0] == '=' && p + 1 < end && p[1] == '=') {
        op = 3;
        p += 2;
      } else if (p[0] == '<') {
        op = 1;
        ++p;
      } else if (p[0] == '>') {
        op = 6;
        ++p;
      } else if (p[0] == '=') {
        op = 3;
        ++p;
      }
    }
    if (op == 0) return known && value > 0;  // A bare name is true when it is available and not zero.
    skip();
    char* numEnd = nullptr;
    const float rhs = strtof(p, &numEnd);
    if (numEnd == p) {
      ok = false;
      return false;
    }
    p = numEnd;
    if (!known) return false;
    switch (op) {
      case 1:
        return value < rhs;
      case 2:
        return value <= rhs;
      case 3:
        return value == rhs;
      case 4:
        return value != rhs;
      case 5:
        return value >= rhs;
      default:
        return value > rhs;
    }
  }
};

bool evalCondition(const char* begin, const char* end, const Vars& vars, bool& valid) {
  CondParser parser{begin, end, vars};
  const bool result = parser.parseOr();
  parser.skip();
  valid = parser.ok && parser.p == end;
  return valid && result;
}

// Renders from p until "[else]" / "[/if]" (when nested) or the end. Returns the pointer where it stopped.
const char* render(const char* p, const Vars& vars, const bool active, const bool nested, std::string& out,
                   bool& stoppedAtElse) {
  stoppedAtElse = false;
  while (*p) {
    if (*p == '%') {
      if (p[1] == '%') {
        if (active) out += '%';
        p += 2;
        continue;
      }
      const char* nameStart = p + 1;
      const char* q = nameStart;
      while (isNameChar(*q)) ++q;
      if (q > nameStart) {
        std::string scratch;
        if (appendToken(nameStart, static_cast<size_t>(q - nameStart), vars, scratch)) {
          if (active) out += scratch;
          p = q;
          continue;
        }
      }
      if (active) out += '%';
      ++p;
      continue;
    }
    if (*p == '[') {
      if (strncmp(p, "[if:", 4) == 0) {
        const char* close = strchr(p + 4, ']');
        if (close) {
          bool valid = false;
          const bool cond = evalCondition(p + 4, close, vars, valid);
          if (valid) {
            bool atElse = false;
            const char* next = render(close + 1, vars, active && cond, true, out, atElse);
            if (atElse) next = render(next, vars, active && !cond, true, out, atElse);
            p = next;
            continue;
          }
        }
      } else if (strncmp(p, "[light]", 7) == 0 || strncmp(p, "[/light]", 8) == 0) {
        const bool on = p[1] != '/';
        if (active) out += on ? StatusBarIcons::LIGHT_ON : StatusBarIcons::LIGHT_OFF;
        p += on ? 7 : 8;
        continue;
      } else if (nested && strncmp(p, "[else]", 6) == 0) {
        stoppedAtElse = true;
        return p + 6;
      } else if (nested && strncmp(p, "[/if]", 5) == 0) {
        return p + 5;
      }
    }
    if (active) out += *p;
    ++p;
  }
  return p;
}

}  // namespace

StrId groupLabel(const int group) { return kGroups[group >= 0 && group < GROUP_COUNT ? group : 0]; }
int tokenCount() { return kTokenCount; }
const Token& token(const int index) { return kTokens[index]; }

int conditionVarCount() {
  int n = 0;
  for (const auto& t : kTokens) n += t.condName[0] ? 1 : 0;
  return n;
}
const Token& conditionVar(const int index) {
  int n = 0;
  for (const auto& t : kTokens) {
    if (!t.condName[0]) continue;
    if (n++ == index) return t;
  }
  return kTokens[0];
}
const char* conditionUnit(const char* condName) {
  if (!strcmp(condName, "batt") || !strcmp(condName, "book_pct") || !strcmp(condName, "chap_pct")) return "%";
  if (strstr(condName, "_min")) return "min";
  return "";
}

bool conditionValue(const char* name, const Vars& v, float& out) {
  const auto set = [&](const float value, const bool available) {
    out = value;
    return available;
  };
  if (!strcmp(name, "batt")) return set(static_cast<float>(v.battery), v.battery >= 0);
  if (!strcmp(name, "book_pct")) return set(v.bookPct, v.bookPct >= 0);
  if (!strcmp(name, "chap_pct")) return set(v.chapPct, v.chapPct >= 0);
  if (!strcmp(name, "page_num")) return set(static_cast<float>(v.pageNum), v.pageNum >= 0);
  if (!strcmp(name, "page_count")) return set(static_cast<float>(v.pageCount), v.pageCount >= 0);
  if (!strcmp(name, "chap_page")) return set(static_cast<float>(v.chapPage), v.chapPage >= 0);
  if (!strcmp(name, "chap_pages")) return set(static_cast<float>(v.chapPages), v.chapPages >= 0);
  if (!strcmp(name, "session_min")) return set(static_cast<float>(v.sessionSec / 60), v.sessionSec >= 0);
  if (!strcmp(name, "today_min")) return set(static_cast<float>(v.todaySec / 60), v.todaySec >= 0);
  if (!strcmp(name, "book_min")) return set(static_cast<float>(v.bookReadSec / 60), v.bookReadSec >= 0);
  out = 0;
  return false;
}

std::string evaluate(const char* tpl, const Vars& vars) {
  std::string out;
  if (!tpl) return out;
  bool atElse = false;
  render(tpl, vars, true, false, out, atElse);
  return out;
}

Vars sampleVars() {
  Vars v;
  v.battery = 85;
  v.bookPct = 38;
  v.chapPct = 62;
  v.pageNum = 8;
  v.pageCount = 32;
  v.chapPage = 8;
  v.chapPages = 13;
  v.sessionSec = 18 * 60;
  v.bookReadSec = 4 * 3600 + 12 * 60;
  v.todaySec = 52 * 60;
  v.title = "Cat Story";
  v.author = "A. Writer";
  v.chapTitle = "Chapter 21";
  v.timeLeftBook = "3h 05m";
  v.timeLeftChapter = "12m";
  v.clock = "14:54";
  v.date = "Dec 9";
  return v;
}

}  // namespace StatusBarTemplate
