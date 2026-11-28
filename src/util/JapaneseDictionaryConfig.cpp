#include "JapaneseDictionaryConfig.h"

#include <DictIndex.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstring>

namespace {

constexpr char kPath[] = "/.crosspoint/jp-dictionaries.txt";
constexpr size_t kMaxItems = 16;
constexpr size_t kMaxFileBytes = 2048;

std::string slotName(const uint8_t dict, const char* fallback) {
  const char* title = DictIndex::slotTitle(dict);
  return (title && *title) ? std::string(title) : std::string(fallback);
}

bool installed(const char* idxPath) { return idxPath && Storage.exists(idxPath); }

// The sources a merged grammar file names on its entries' first lines (U+E001 + name), in the
// order they first appear. Reads the file in small blocks; a grammar file is a few megabytes.
void grammarSources(std::vector<std::string>& out) {
  HalFile file;
  if (!Storage.openFileForRead("JPDICT", DictIndex::grammarDatPath(), file)) return;
  constexpr size_t kBlock = 4096;
  auto buffer = makeUniqueNoThrow<uint8_t[]>(kBlock + 64);
  if (!buffer) {
    LOG_ERR("JPDICT", "OOM scanning grammar sources");
    return;
  }
  std::string carry;
  while (out.size() < kMaxItems) {
    const int got = file.read(buffer.get(), kBlock);
    if (got <= 0) break;
    std::string chunk = carry;
    chunk.append(reinterpret_cast<const char*>(buffer.get()), static_cast<size_t>(got));
    size_t pos = 0;
    while ((pos = chunk.find("\xEE\x80\x81", pos)) != std::string::npos) {
      const size_t end = chunk.find('\n', pos);
      if (end == std::string::npos) break;  // finish it with the next block
      std::string name = chunk.substr(pos + 3, end - pos - 3);
      while (!name.empty() && (name.back() == ' ' || name.back() == '\r')) name.pop_back();
      if (!name.empty() && std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
      pos = end;
    }
    // Keep a partial marker line for the next block.
    const size_t lastMarker = chunk.rfind("\xEE\x80\x81");
    carry = (lastMarker != std::string::npos && chunk.find('\n', lastMarker) == std::string::npos)
                ? chunk.substr(lastMarker)
                : chunk.substr(chunk.size() > 2 ? chunk.size() - 2 : 0);
  }
  file.close();
}

}  // namespace

std::string JapaneseDictionaryConfig::vocabName() { return slotName(DictIndex::DICT_JMDICT, "JMdict"); }
std::string JapaneseDictionaryConfig::namesName() { return slotName(DictIndex::DICT_NAMES, "JMnedict"); }
std::string JapaneseDictionaryConfig::kanjiName() { return slotName(DictIndex::DICT_KANJI, "Kanji"); }
std::string JapaneseDictionaryConfig::grammarName() { return slotName(DictIndex::DICT_GRAMMAR, "Grammar"); }

bool JapaneseDictionaryConfig::load() {
  items_.clear();
  std::string text;
  if (!Storage.exists(kPath) || !Storage.readFileToString("JPDICT", kPath, kMaxFileBytes, text)) return false;
  size_t start = 0;
  while (start < text.size() && items_.size() < kMaxItems) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string line = text.substr(start, end - start);
    start = end + 1;
    if (line.size() < 3 || line[1] != '\t') continue;
    Item item;
    item.enabled = line[0] == '1';
    item.name = line.substr(2);
    while (!item.name.empty() && item.name.back() == '\r') item.name.pop_back();
    if (!item.name.empty()) items_.push_back(std::move(item));
  }
  return true;
}

bool JapaneseDictionaryConfig::save() const {
  std::string text;
  for (const auto& item : items_) {
    text += item.enabled ? "1\t" : "0\t";
    text += item.name;
    text += '\n';
  }
  HalFile file;
  if (!Storage.openFileForWrite("JPDICT", kPath, file)) {
    LOG_ERR("JPDICT", "Cannot write %s", kPath);
    return false;
  }
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size()) == text.size();
  file.close();
  return ok;
}

void JapaneseDictionaryConfig::refreshInstalled() {
  const bool hadSaved = load();
  std::vector<Item> found;
  const auto add = [&](const std::string& name, const bool enabled) {
    if (std::none_of(found.begin(), found.end(), [&](const Item& i) { return i.name == name; })) {
      found.push_back({name, enabled});
    }
  };
  DictIndex::releaseCaches();
  if (installed(DictIndex::vocabIdxPath())) add(vocabName(), true);
  if (installed(DictIndex::grammarIdxPath())) {
    std::vector<std::string> sources;
    grammarSources(sources);
    if (sources.empty()) sources.push_back(grammarName());
    // The file's title names the dictionary merged into it first: list that one first.
    const auto first = std::find(sources.begin(), sources.end(), grammarName());
    if (first != sources.end()) std::rotate(sources.begin(), first, first + 1);
    for (const auto& source : sources) add(source, true);
  }
  if (installed(DictIndex::kanjiIdxPath())) add(kanjiName(), true);
  if (installed(DictIndex::namesIdxPath())) add(namesName(), false);
  DictIndex::releaseCaches();

  // The saved order first (for what is still installed), then anything new, in discovery order.
  std::vector<Item> ordered;
  if (hadSaved) {
    for (const auto& saved : items_) {
      if (std::any_of(found.begin(), found.end(), [&](const Item& i) { return i.name == saved.name; })) {
        ordered.push_back(saved);
      }
    }
  }
  for (const auto& item : found) {
    if (std::none_of(ordered.begin(), ordered.end(), [&](const Item& i) { return i.name == item.name; })) {
      ordered.push_back(item);
    }
  }
  items_ = std::move(ordered);
}

int JapaneseDictionaryConfig::rank(const std::string& name) const {
  for (size_t i = 0; i < items_.size(); ++i) {
    if (items_[i].name == name) return static_cast<int>(i);
  }
  return static_cast<int>(kMaxItems);
}

bool JapaneseDictionaryConfig::enabled(const std::string& name) const {
  for (const auto& item : items_) {
    if (item.name == name) return item.enabled;
  }
  // Not listed: shown, except the names dictionary, which starts hidden.
  return name != namesName();
}
