#include "JapaneseStudyWords.h"

#include <HalStorage.h>
#include <Logging.h>
#include <OwnedFileSwap.h>
#include <Utf8.h>
#include <common/FsApiConstants.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>

namespace {
constexpr char kHeader[] = "#crossink-jp-study 1\n";
constexpr size_t kFields = 8;
constexpr size_t kMaxLine = 1280;
std::mutex studyMutex;
constexpr char kExportTimePath[] = "/.crosspoint/jp-study-export.txt";
// Hashes of the saved headword+reading pairs, loaded once; at most 8 KB.
std::vector<uint32_t> keys;
bool keysLoaded = false;

uint32_t keyOf(const std::string& headword, const std::string& reading) {
  uint32_t hash = 2166136261U;
  const auto add = [&hash](const char c) {
    hash ^= static_cast<uint8_t>(c);
    hash *= 16777619U;
  };
  for (const char c : headword) add(c);
  add('\x1f');
  for (const char c : reading) add(c);
  return hash;
}

// A field on one line, free of separators and cut to a byte limit at a character boundary.
std::string clean(const std::string& value, const size_t limit) {
  std::string out = value.substr(0, std::min(value.size(), limit));
  if (value.size() > limit) out.resize(utf8SafeTruncateBuffer(out.data(), static_cast<int>(out.size())));
  for (char& c : out)
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  return out;
}

bool parse(const std::string& line, JapaneseStudyWord& out) {
  std::string fields[kFields];
  size_t start = 0;
  for (size_t i = 0; i < kFields; ++i) {
    const size_t tab = line.find('\t', start);
    if ((tab == std::string::npos) != (i == kFields - 1)) return false;
    fields[i] = line.substr(start, tab == std::string::npos ? std::string::npos : tab - start);
    start = tab + 1;
  }
  out.time = static_cast<uint32_t>(strtoul(fields[0].c_str(), nullptr, 10));
  out.headword = std::move(fields[1]);
  out.reading = std::move(fields[2]);
  out.surface = std::move(fields[3]);
  out.meaning = std::move(fields[4]);
  out.dictionary = std::move(fields[5]);
  out.sentence = std::move(fields[6]);
  out.book = std::move(fields[7]);
  return !out.headword.empty();
}

// Calls fn(offset, line) for every complete word line. False on a read error.
template <typename Fn>
bool forEachLine(Fn fn) {
  if (!OwnedFileSwap::recover(JapaneseStudyWords::kPath)) return false;
  if (!Storage.exists(JapaneseStudyWords::kPath)) return true;
  HalFile file;
  if (!Storage.openFileForRead("JPSW", JapaneseStudyWords::kPath, file)) return false;
  char chunk[256];
  std::string line;
  uint32_t offset = 0;
  uint32_t lineStart = 0;
  bool overflow = false;
  while (true) {
    const int count = file.read(chunk, sizeof(chunk));
    if (count < 0) {
      file.close();
      LOG_ERR("JPSW", "Cannot read study words");
      return false;
    }
    if (count == 0) break;
    for (int i = 0; i < count; ++i, ++offset) {
      if (chunk[i] != '\n') {
        if (line.size() < kMaxLine) {
          line.push_back(chunk[i]);
        } else {
          overflow = true;
        }
        continue;
      }
      if (!overflow && !line.empty() && line[0] != '#') fn(lineStart, line);
      line.clear();
      overflow = false;
      lineStart = offset + 1;
    }
  }
  return file.close();
}

void loadKeys() {
  if (keysLoaded) return;
  keys.clear();
  keysLoaded = forEachLine([](uint32_t, const std::string& line) {
    JapaneseStudyWord word;
    if (keys.size() < JapaneseStudyWords::kMaxWords && parse(line, word)) {
      keys.push_back(keyOf(word.headword, word.reading));
    }
  });
}

bool hasKey(const uint32_t key) { return std::find(keys.begin(), keys.end(), key) != keys.end(); }

bool writeAll(HalFile& file, const std::string& text) { return file.write(text.data(), text.size()) == text.size(); }

std::string html(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (const char c : text) {
    if (c == '&') {
      out += "&amp;";
    } else if (c == '<') {
      out += "&lt;";
    } else if (c == '>') {
      out += "&gt;";
    } else {
      out.push_back(c);
    }
  }
  return out;
}
}  // namespace

JapaneseStudyWords::AddResult JapaneseStudyWords::add(const JapaneseStudyWord& word) {
  std::lock_guard<std::mutex> lock(studyMutex);
  const std::string headword = clean(word.headword, 64);
  const std::string reading = clean(word.reading, 64);
  if (headword.empty()) return AddResult::Failed;
  loadKeys();
  if (!keysLoaded) return AddResult::Failed;
  const uint32_t key = keyOf(headword, reading);
  if (hasKey(key)) return AddResult::AlreadySaved;
  if (keys.size() >= kMaxWords) return AddResult::Full;

  Storage.mkdir("/.crosspoint");
  // A line cut short by a power loss is closed off, so the new line stays whole.
  bool needsBreak = false;
  bool isNew = true;
  if (Storage.exists(kPath)) {
    HalFile existing;
    if (!Storage.openFileForRead("JPSW", kPath, existing)) return AddResult::Failed;
    const size_t size = existing.fileSize();
    isNew = size == 0;
    if (size > 0) needsBreak = !existing.seek(size - 1) || existing.read() != '\n';
    existing.close();
  }
  std::string line = isNew ? kHeader : (needsBreak ? "\n" : "");
  line += std::to_string(word.time);
  for (const auto& field : {headword, reading, clean(word.surface, 64), clean(word.meaning, 240),
                            clean(word.dictionary, 48), clean(word.sentence, 360), clean(word.book, 96)}) {
    line += '\t';
    line += field;
  }
  line += '\n';
  HalFile file = Storage.open(kPath, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("JPSW", "Cannot open study words for writing");
    return AddResult::Failed;
  }
  const bool ok = writeAll(file, line) && file.sync();
  if (!file.close() || !ok) {
    LOG_ERR("JPSW", "Cannot save study word");
    keysLoaded = false;
    return AddResult::Failed;
  }
  keys.push_back(key);
  return AddResult::Added;
}

bool JapaneseStudyWords::contains(const std::string& headword, const std::string& reading) {
  std::lock_guard<std::mutex> lock(studyMutex);
  loadKeys();
  return hasKey(keyOf(clean(headword, 64), clean(reading, 64)));
}

bool JapaneseStudyWords::buildIndex(std::vector<uint32_t>& offsets) {
  std::lock_guard<std::mutex> lock(studyMutex);
  offsets.clear();
  return forEachLine([&offsets](const uint32_t offset, const std::string& line) {
    JapaneseStudyWord word;
    if (offsets.size() < kMaxWords && parse(line, word)) offsets.push_back(offset);
  });
}

bool JapaneseStudyWords::readAt(const uint32_t offset, JapaneseStudyWord& out) {
  std::lock_guard<std::mutex> lock(studyMutex);
  HalFile file;
  if (!Storage.openFileForRead("JPSW", kPath, file)) return false;
  std::string line;
  if (file.seek(offset)) {
    char chunk[128];
    bool done = false;
    while (!done && line.size() < kMaxLine) {
      const int count = file.read(chunk, sizeof(chunk));
      if (count <= 0) break;
      for (int i = 0; i < count && !done; ++i) {
        done = chunk[i] == '\n';
        if (!done) line.push_back(chunk[i]);
      }
    }
  }
  file.close();
  return parse(line, out);
}

bool JapaneseStudyWords::removeAt(const uint32_t offset) {
  std::lock_guard<std::mutex> lock(studyMutex);
  const std::string temp = std::string(kPath) + ".tmp";
  HalFile destination;
  if (!Storage.openFileForWrite("JPSW", temp.c_str(), destination)) return false;
  bool ok = writeAll(destination, kHeader);
  bool found = false;
  const bool read = forEachLine([&](const uint32_t at, const std::string& line) {
    if (at == offset) {
      found = true;
    } else if (ok) {
      ok = writeAll(destination, line) && writeAll(destination, "\n");
    }
  });
  ok = ok && destination.sync();
  const bool closed = destination.close();
  keysLoaded = false;
  if (!read || !found || !ok || !closed || !OwnedFileSwap::publish(kPath, temp)) {
    LOG_ERR("JPSW", "Cannot remove study word");
    Storage.remove(temp.c_str());
    return false;
  }
  return true;
}

bool JapaneseStudyWords::exportAnki(int& count) {
  std::lock_guard<std::mutex> lock(studyMutex);
  count = 0;
  const std::string temp = std::string(kExportPath) + ".tmp";
  HalFile destination;
  if (!Storage.openFileForWrite("JPSW", temp.c_str(), destination)) return false;
  bool ok = writeAll(destination,
                     "#separator:tab\n#html:true\n"
                     "#columns:Word\tReading\tMeaning\tSentence\tDictionary\tBook\n");
  const bool read = forEachLine([&](uint32_t, const std::string& line) {
    JapaneseStudyWord word;
    if (!ok || !parse(line, word)) return;
    // Mark the word inside its sentence, as it appears on the page.
    std::string sentence = html(word.sentence);
    const std::string mark = html(word.surface.empty() ? word.headword : word.surface);
    const size_t at = mark.empty() ? std::string::npos : sentence.find(mark);
    if (at != std::string::npos) {
      sentence.insert(at + mark.size(), "</b>");
      sentence.insert(at, "<b>");
    }
    std::string out = html(word.headword);
    for (const auto& field :
         {html(word.reading), html(word.meaning), sentence, html(word.dictionary), html(word.book)}) {
      out += '\t';
      out += field;
    }
    out += '\n';
    ok = writeAll(destination, out);
    if (ok) ++count;
  });
  ok = ok && destination.sync();
  const bool closed = destination.close();
  if (!read || !ok || !closed || !OwnedFileSwap::publish(kExportPath, temp)) {
    LOG_ERR("JPSW", "Cannot export study words");
    Storage.remove(temp.c_str());
    return false;
  }
  const std::string now = std::to_string(static_cast<uint32_t>(time(nullptr)));
  if (!OwnedFileSwap::save("JPSW", kExportTimePath, reinterpret_cast<const uint8_t*>(now.data()), now.size())) {
    LOG_ERR("JPSW", "Cannot remember the export time");
  }
  return true;
}

uint32_t JapaneseStudyWords::lastExportTime() {
  std::lock_guard<std::mutex> lock(studyMutex);
  HalFile file;
  if (!Storage.exists(kExportTimePath) || !Storage.openFileForRead("JPSW", kExportTimePath, file)) return 0;
  char text[16]{};
  const int count = file.read(text, sizeof(text) - 1);
  file.close();
  return count > 0 ? static_cast<uint32_t>(strtoul(text, nullptr, 10)) : 0;
}

bool JapaneseStudyWords::forEach(void (*visit)(void*, const JapaneseStudyWord&), void* context) {
  std::lock_guard<std::mutex> lock(studyMutex);
  return forEachLine([&](uint32_t, const std::string& line) {
    JapaneseStudyWord word;
    if (parse(line, word)) visit(context, word);
  });
}
