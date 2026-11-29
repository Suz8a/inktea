#include "ReadingLog.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <OwnedFileSwap.h>
#include <common/FsApiConstants.h>

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/ReadingSessionJournal.h"
#include "activities/reader/ReadingStatsUtils.h"
#include "sync/BookSyncFile.h"

namespace ReadingLog {
namespace {
constexpr const char* kDirectory = "/.crosspoint/insights";
constexpr const char* kDays = "/.crosspoint/insights/days.tsv";
constexpr const char* kBooks = "/.crosspoint/insights/books.tsv";
// Holds the time logging began; its second line marks the history import as done.
constexpr const char* kSince = "/.crosspoint/insights/since.txt";
constexpr size_t kPendingSlots = 6;
constexpr uint32_t kFlushSeconds = 300;
constexpr size_t kCompactBytes = 96 * 1024;
constexpr size_t kMaxBooks = 200;

std::recursive_mutex logMutex;
Day pending[kPendingSlots];
size_t pendingCount = 0;
uint32_t pendingSeconds = 0;
// When the oldest activity of this boot began, in the session journal's UTC seconds.
uint64_t firstActivity = 0;

// Now on the reader's clock, as the session journal timestamps its records; 0 if unknown.
uint64_t clockSeconds() {
  ReadingStatsDateTime now;
  if (!getCurrentLocalDailyReadingDateTime(now) || SETTINGS.clockUtcOffsetQ > 104) return 0;
  return 946684800ULL + uint64_t(readingStatsDayIndex(now.date)) * 86400 + now.hour * 3600u + now.minute * 60u +
         now.second - int64_t(int(SETTINGS.clockUtcOffsetQ) - 48) * 900;
}

std::string clean(std::string value) {
  if (value.size() > 160) {
    size_t end = 160;
    while (end > 0 && (static_cast<uint8_t>(value[end]) & 0xC0) == 0x80) --end;
    value.resize(end);
  }
  for (char& c : value)
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  return value;
}

template <typename Fn>
bool forEachLine(const char* path, Fn fn) {
  if (!OwnedFileSwap::recover(path)) return false;
  if (!Storage.exists(path)) return true;
  HalFile file;
  if (!Storage.openFileForRead("RLOG", path, file)) return false;
  char chunk[256];
  std::string line;
  while (true) {
    const int count = file.read(chunk, sizeof(chunk));
    if (count < 0) {
      file.close();
      LOG_ERR("RLOG", "Cannot read %s", path);
      return false;
    }
    if (count == 0) break;
    for (int i = 0; i < count; ++i) {
      if (chunk[i] != '\n') {
        if (line.size() < 1400) line.push_back(chunk[i]);
        continue;
      }
      if (!line.empty()) fn(line);
      line.clear();
    }
  }
  return file.close();
}

std::vector<std::string> split(const std::string& line) {
  std::vector<std::string> fields;
  size_t start = 0;
  while (true) {
    const size_t tab = line.find('\t', start);
    fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
    if (tab == std::string::npos) return fields;
    start = tab + 1;
  }
}

bool parseDay(const std::string& line, Day& out) {
  const char* at = line.c_str();
  uint32_t* fields[] = {&out.day, &out.book, &out.seconds, &out.chars, &out.charSeconds, &out.lookups, &out.highlights};
  for (size_t i = 0; i < 7; ++i) {
    char* end = nullptr;
    *fields[i] = static_cast<uint32_t>(strtoul(at, &end, 10));
    if (end == at || (i < 6 && *end != '\t') || (i == 6 && *end != '\0')) return false;
    at = end + 1;
  }
  return true;
}

std::string dayLine(const Day& d) {
  char line[96];
  snprintf(line, sizeof(line), "%lu\t%lu\t%lu\t%lu\t%lu\t%lu\t%lu\n", static_cast<unsigned long>(d.day),
           static_cast<unsigned long>(d.book), static_cast<unsigned long>(d.seconds),
           static_cast<unsigned long>(d.chars), static_cast<unsigned long>(d.charSeconds),
           static_cast<unsigned long>(d.lookups), static_cast<unsigned long>(d.highlights));
  return line;
}

void merge(Day& into, const Day& delta) {
  into.seconds += delta.seconds;
  into.chars += delta.chars;
  into.charSeconds += delta.charSeconds;
  into.lookups += delta.lookups;
  into.highlights += delta.highlights;
}

bool ensureDirectory() {
  Storage.mkdir("/.crosspoint");
  if (!Storage.exists(kDirectory) && !Storage.mkdir(kDirectory)) {
    LOG_ERR("RLOG", "Cannot create the insights directory");
    return false;
  }
  if (!Storage.exists(kSince)) {
    char text[24];
    const uint64_t since = firstActivity ? firstActivity : clockSeconds();
    if (since == 0) return false;
    const int length = snprintf(text, sizeof(text), "%llu\n", static_cast<unsigned long long>(since));
    return OwnedFileSwap::save("RLOG", kSince, reinterpret_cast<const uint8_t*>(text), length);
  }
  return true;
}

bool append(const char* path, const std::string& text) {
  HalFile file = Storage.open(path, O_WRONLY | O_CREAT | O_AT_END);
  if (!file) {
    LOG_ERR("RLOG", "Cannot write %s", path);
    return false;
  }
  const bool ok = file.write(text.data(), text.size()) == text.size() && file.sync();
  return file.close() && ok;
}

// Merges the many small checkpoint rows of a day into one.
bool compact() {
  HalFile file;
  if (!Storage.exists(kDays) || !Storage.openFileForRead("RLOG", kDays, file)) return true;
  const size_t size = file.fileSize();
  file.close();
  if (size < kCompactBytes) return true;
  std::vector<Day> rows;
  if (!forEachLine(kDays, [&rows](const std::string& line) {
        Day d;
        if (!parseDay(line, d)) return;
        for (auto it = rows.rbegin(); it != rows.rend() && it - rows.rbegin() < 40; ++it) {
          if (it->day == d.day && it->book == d.book) {
            merge(*it, d);
            return;
          }
        }
        rows.push_back(d);
      })) {
    return false;
  }
  const std::string temp = std::string(kDays) + ".tmp";
  HalFile out;
  if (!Storage.openFileForWrite("RLOG", temp.c_str(), out)) return false;
  bool ok = true;
  for (const Day& d : rows) {
    const std::string line = dayLine(d);
    ok = ok && out.write(line.data(), line.size()) == line.size();
  }
  ok = ok && out.sync();
  if (!out.close() || !ok || !OwnedFileSwap::publish(kDays, temp)) {
    Storage.remove(temp.c_str());
    return false;
  }
  return true;
}
}  // namespace

uint32_t keyFor(const std::string& path) {
  uint32_t hash = 2166136261U;
  for (const char c : path) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619U;
  return hash;
}

void add(const Day& delta) {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  size_t slot = 0;
  while (slot < pendingCount && (pending[slot].day != delta.day || pending[slot].book != delta.book)) ++slot;
  if (slot == pendingCount) {
    if (pendingCount == kPendingSlots && !flush()) return;
    slot = pendingCount++;
    pending[slot] = {delta.day, delta.book};
  }
  merge(pending[slot], delta);
  if (firstActivity == 0) {
    // A little earlier than the reading itself, so its journal record is never imported again.
    const uint64_t now = clockSeconds();
    if (now > delta.seconds + 60) firstActivity = now - delta.seconds - 60;
  }
  pendingSeconds += delta.seconds;
  if (pendingSeconds >= kFlushSeconds) flush();
}

bool flush() {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  if (pendingCount == 0) return true;
  if (!ensureDirectory()) return false;
  std::string text;
  for (size_t i = 0; i < pendingCount; ++i) text += dayLine(pending[i]);
  if (!OwnedFileSwap::recover(kDays) || !append(kDays, text)) return false;
  pendingCount = 0;
  pendingSeconds = 0;
  return true;
}

bool forEachDay(void (*visit)(void*, const Day&), void* context) {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  flush();
  compact();
  return forEachLine(kDays, [&](const std::string& line) {
    Day d;
    if (parseDay(line, d)) visit(context, d);
  });
}

bool forEachBook(void (*visit)(void*, const Book&), void* context) {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  size_t count = 0;
  return forEachLine(kBooks, [&](const std::string& line) {
    const auto f = split(line);
    if (f.size() != 8 || count++ >= kMaxBooks) return;
    Book book{static_cast<uint32_t>(strtoul(f[0].c_str(), nullptr, 10)), f[1], f[2], f[3], f[4], f[5], f[6], f[7]};
    visit(context, book);
  });
}

bool findBook(const uint32_t key) {
  struct Search {
    uint32_t key;
    bool found;
  } search{key, false};
  forEachBook(
      [](void* context, const Book& book) {
        auto& s = *static_cast<Search*>(context);
        if (book.key == s.key) s.found = true;
      },
      &search);
  return search.found;
}

bool saveBook(const Book& book) {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  if (!ensureDirectory() || !OwnedFileSwap::recover(kBooks)) return false;
  std::string line = std::to_string(book.key);
  for (const auto& field :
       {book.path, book.title, book.author, book.language, book.series, book.seriesIndex, book.genre}) {
    line += '\t';
    line += clean(field);
  }
  line += '\n';
  return append(kBooks, line);
}

bool registerBook(const std::string& path) {
  const uint32_t key = keyFor(path);
  if (findBook(key)) return true;
  if (!FsHelpers::hasEpubExtension(path) || !Storage.exists(path.c_str())) return false;
  auto epub = makeUniqueNoThrow<Epub>(path, "/.crosspoint");
  if (!epub) {
    LOG_ERR("RLOG", "OOM reading book metadata");
    return false;
  }
  Book book;
  book.key = key;
  book.path = path;
  Epub::SyncMetadata sync;
  if (!epub->loadMetadata(book.title, book.author, false, &book.series, &book.genre, &book.seriesIndex)) {
    LOG_ERR("RLOG", "No metadata for %s", path.c_str());
  }
  // The language is only in the reader's metadata cache.
  if (epub->load(false, true)) book.language = epub->getLanguage();
  if (book.title.empty()) book.title = path.substr(path.find_last_of('/') + 1);
  return saveBook(book);
}

bool needsImport() {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  int lines = 0;
  forEachLine(kSince, [&lines](const std::string&) { ++lines; });
  return lines < 2;
}

bool importHistory() {
  std::lock_guard<std::recursive_mutex> lock(logMutex);
  if (!ensureDirectory()) return false;
  uint64_t since = 0;
  int lines = 0;
  forEachLine(kSince, [&](const std::string& line) {
    if (lines++ == 0) since = strtoull(line.c_str(), nullptr, 10);
  });
  if (lines >= 2) return true;

  struct Import {
    std::vector<std::pair<std::string, uint32_t>> documents;
    std::vector<Day> days;
    uint64_t since;
  } import{{}, {}, since};
  RECENT_BOOKS.ensureLoaded();
  for (const RecentBook& recent : RECENT_BOOKS.getBooks()) {
    if (!registerBook(recent.path)) continue;
    import.documents.emplace_back(BookSyncFile::documentId(recent.path), keyFor(recent.path));
  }
  if (!ReadingSessionJournal::forEach(
          [](void* context, const ReadingSessionJournal::Record& record) {
            auto& in = *static_cast<Import*>(context);
            if (record.startedAt >= in.since) return;  // already logged as it was read
            const auto match = std::find_if(in.documents.begin(), in.documents.end(),
                                            [&](const auto& d) { return d.first == record.document; });
            if (match == in.documents.end()) return;
            const int64_t local = int64_t(record.startedAt) + record.utcOffsetMinutes * 60 - 946684800LL;
            if (local < 0) return;
            Day delta{static_cast<uint32_t>(local / 86400), match->second, record.seconds};
            for (Day& d : in.days) {
              if (d.day == delta.day && d.book == delta.book) {
                merge(d, delta);
                return;
              }
            }
            in.days.push_back(delta);
          },
          &import)) {
    return false;
  }
  std::string text;
  for (const Day& d : import.days) text += dayLine(d);
  if (!text.empty() && (!OwnedFileSwap::recover(kDays) || !append(kDays, text))) return false;
  LOG_INF("RLOG", "Imported %u days of reading history", static_cast<unsigned>(import.days.size()));
  return append(kSince, "imported\n");
}
}  // namespace ReadingLog
