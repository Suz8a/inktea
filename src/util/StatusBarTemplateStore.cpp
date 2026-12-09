#include "StatusBarTemplateStore.h"

#include <HalStorage.h>
#include <Logging.h>

namespace {
constexpr char kPath[] = "/.crosspoint/status-bar-templates.txt";
constexpr size_t kMaxFileBytes = 1536;
const char* const kKeys[2][3] = {{"top.left", "top.center", "top.right"},
                                 {"bottom.left", "bottom.center", "bottom.right"}};
}  // namespace

StatusBarTemplateStore& StatusBarTemplateStore::instance() {
  static StatusBarTemplateStore store;
  return store;
}

void StatusBarTemplateStore::ensureLoaded() {
  if (loaded_) return;
  loaded_ = true;
  std::string file;
  if (!Storage.exists(kPath) || !Storage.readFileToString("SBTPL", kPath, kMaxFileBytes, file)) return;
  size_t start = 0;
  while (start < file.size()) {
    size_t end = file.find('\n', start);
    if (end == std::string::npos) end = file.size();
    std::string line = file.substr(start, end - start);
    start = end + 1;
    while (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t tab = line.find('\t');
    if (tab == std::string::npos) continue;
    const std::string key = line.substr(0, tab);
    for (int bar = 0; bar < 2; ++bar) {
      for (int col = 0; col < 3; ++col) {
        if (key == kKeys[bar][col]) text_[bar][col] = line.substr(tab + 1, kMaxLength);
      }
    }
  }
}

const std::string& StatusBarTemplateStore::get(const ReaderStatusBarPosition position, const Column column) {
  ensureLoaded();
  return text_[position == ReaderStatusBarPosition::Top ? 0 : 1][column];
}

bool StatusBarTemplateStore::anyFor(const ReaderStatusBarPosition position) {
  ensureLoaded();
  const int bar = position == ReaderStatusBarPosition::Top ? 0 : 1;
  return !text_[bar][0].empty() || !text_[bar][1].empty() || !text_[bar][2].empty();
}

bool StatusBarTemplateStore::set(const ReaderStatusBarPosition position, const Column column, const std::string& text) {
  ensureLoaded();
  std::string clean;
  for (const char c : text) {
    if (c != '\n' && c != '\r' && c != '\t') clean += c;
  }
  if (clean.size() > kMaxLength) clean.resize(kMaxLength);
  text_[position == ReaderStatusBarPosition::Top ? 0 : 1][column] = clean;
  return save();
}

bool StatusBarTemplateStore::clear(const ReaderStatusBarPosition position) {
  ensureLoaded();
  for (auto& t : text_[position == ReaderStatusBarPosition::Top ? 0 : 1]) t.clear();
  return save();
}

bool StatusBarTemplateStore::save() const {
  std::string out;
  for (int bar = 0; bar < 2; ++bar) {
    for (int col = 0; col < 3; ++col) {
      if (text_[bar][col].empty()) continue;
      out += kKeys[bar][col];
      out += '\t';
      out += text_[bar][col];
      out += '\n';
    }
  }
  HalFile file;
  if (!Storage.openFileForWrite("SBTPL", kPath, file)) {
    LOG_ERR("SBTPL", "Cannot write %s", kPath);
    return false;
  }
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(out.data()), out.size()) == out.size();
  file.close();
  if (!ok) LOG_ERR("SBTPL", "Short write to %s", kPath);
  return ok;
}
