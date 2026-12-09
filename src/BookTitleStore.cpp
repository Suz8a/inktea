#include "BookTitleStore.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>

namespace {
constexpr char kPath[] = "/.crosspoint/book-titles.txt";
constexpr size_t kMaxFileBytes = 64 * 1024;
const std::string kEmpty;
}  // namespace

BookTitleStore& BookTitleStore::instance() {
  static BookTitleStore store;
  return store;
}

void BookTitleStore::ensureLoaded() {
  if (loaded_) return;
  loaded_ = true;
  std::string file;
  if (!Storage.exists(kPath) || !Storage.readFileToString("BKTITLE", kPath, kMaxFileBytes, file)) return;
  size_t start = 0;
  while (start < file.size() && entries_.size() < kMaxTitles) {
    size_t end = file.find('\n', start);
    if (end == std::string::npos) end = file.size();
    std::string line = file.substr(start, end - start);
    start = end + 1;
    while (!line.empty() && line.back() == '\r') line.pop_back();
    const size_t tab = line.find('\t');
    if (tab == std::string::npos || tab == 0 || tab + 1 >= line.size()) continue;
    entries_.push_back({line.substr(0, tab), line.substr(tab + 1)});
  }
}

const std::string& BookTitleStore::get(const std::string& path) {
  ensureLoaded();
  for (const auto& entry : entries_) {
    if (entry.path == path) return entry.title;
  }
  return kEmpty;
}

bool BookTitleStore::has(const std::string& path) { return !get(path).empty(); }

bool BookTitleStore::set(const std::string& path, const std::string& title) {
  ensureLoaded();
  std::string clean = title;
  for (auto& c : clean) {
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  }
  const size_t first = clean.find_first_not_of(' ');
  clean = first == std::string::npos ? std::string{} : clean.substr(first, clean.find_last_not_of(' ') - first + 1);

  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == path; });
  if (clean.empty()) {
    if (it == entries_.end()) return true;
    entries_.erase(it);
    return save();
  }
  if (it != entries_.end()) {
    it->title = clean;
  } else if (entries_.size() < kMaxTitles) {
    entries_.push_back({path, clean});
  } else {
    LOG_ERR("BKTITLE", "Title list is full (%u)", static_cast<unsigned>(kMaxTitles));
    return false;
  }
  return save();
}

void BookTitleStore::remove(const std::string& path) {
  ensureLoaded();
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == path; });
  if (it == entries_.end()) return;
  entries_.erase(it);
  save();
}

void BookTitleStore::move(const std::string& oldPath, const std::string& newPath) {
  ensureLoaded();
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.path == oldPath; });
  if (it == entries_.end()) return;
  it->path = newPath;
  save();
}

bool BookTitleStore::save() const {
  std::string out;
  for (const auto& entry : entries_) {
    out += entry.path;
    out += '\t';
    out += entry.title;
    out += '\n';
  }
  HalFile file;
  if (!Storage.openFileForWrite("BKTITLE", kPath, file)) {
    LOG_ERR("BKTITLE", "Cannot write %s", kPath);
    return false;
  }
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(out.data()), out.size()) == out.size();
  file.close();
  if (!ok) LOG_ERR("BKTITLE", "Short write to %s", kPath);
  return ok;
}
