#pragma once
#include <string>

#include "ReaderStatusBarConfig.h"

// The six custom status bar templates (top/bottom bar x left/center/right), kept in
// /.crosspoint/status-bar-templates.txt so the settings file format is unchanged. An empty template keeps the
// bar's normal items for that position.
class StatusBarTemplateStore {
 public:
  enum Column : uint8_t { Left = 0, Center = 1, Right = 2 };
  static constexpr size_t kMaxLength = 160;

  static StatusBarTemplateStore& instance();

  const std::string& get(ReaderStatusBarPosition position, Column column);
  bool set(ReaderStatusBarPosition position, Column column, const std::string& text);
  bool anyFor(ReaderStatusBarPosition position);
  bool clear(ReaderStatusBarPosition position);

 private:
  std::string text_[2][3];
  bool loaded_ = false;
  void ensureLoaded();
  bool save() const;
};

#define STATUS_BAR_TEMPLATES StatusBarTemplateStore::instance()
