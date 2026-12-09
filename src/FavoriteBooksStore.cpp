#include "FavoriteBooksStore.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>

namespace {
constexpr char kPath[] = "/.crosspoint/favorite-books.txt";
constexpr size_t kMaxFileBytes = 32 * 1024;
}  // namespace

FavoriteBooksStore& FavoriteBooksStore::instance() {
  static FavoriteBooksStore store;
  return store;
}

void FavoriteBooksStore::ensureLoaded() {
  if (loaded_) return;
  loaded_ = true;
  std::string file;
  if (!Storage.exists(kPath) || !Storage.readFileToString("FAVBK", kPath, kMaxFileBytes, file)) return;
  size_t start = 0;
  while (start < file.size() && paths_.size() < kMaxBooks) {
    size_t end = file.find('\n', start);
    if (end == std::string::npos) end = file.size();
    std::string line = file.substr(start, end - start);
    start = end + 1;
    while (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty()) paths_.push_back(std::move(line));
  }
}

bool FavoriteBooksStore::contains(const std::string& path) {
  ensureLoaded();
  return std::find(paths_.begin(), paths_.end(), path) != paths_.end();
}

size_t FavoriteBooksStore::count() {
  ensureLoaded();
  return paths_.size();
}

bool FavoriteBooksStore::toggle(const std::string& path) {
  ensureLoaded();
  const auto it = std::find(paths_.begin(), paths_.end(), path);
  bool nowFavorite = false;
  if (it != paths_.end()) {
    paths_.erase(it);
  } else if (paths_.size() < kMaxBooks) {
    paths_.push_back(path);
    nowFavorite = true;
  } else {
    LOG_ERR("FAVBK", "Favorite list is full (%u)", static_cast<unsigned>(kMaxBooks));
  }
  save();
  return nowFavorite;
}

void FavoriteBooksStore::remove(const std::string& path) {
  ensureLoaded();
  const auto it = std::find(paths_.begin(), paths_.end(), path);
  if (it == paths_.end()) return;
  paths_.erase(it);
  save();
}

bool FavoriteBooksStore::save() const {
  std::string out;
  for (const auto& path : paths_) {
    out += path;
    out += '\n';
  }
  HalFile file;
  if (!Storage.openFileForWrite("FAVBK", kPath, file)) {
    LOG_ERR("FAVBK", "Cannot write %s", kPath);
    return false;
  }
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(out.data()), out.size()) == out.size();
  file.close();
  if (!ok) LOG_ERR("FAVBK", "Short write to %s", kPath);
  return ok;
}
