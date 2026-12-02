#include "JapaneseLookupActivity.h"

#include <DictIndex.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "FilenameFontSystem.h"
#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "components/UiAppHelpers.h"
#include "components/icons/inkteaIcons.h"
#include "fontIds.h"
#include "util/DictionaryActivityUtils.h"
#include "util/JapaneseDictionaryConfig.h"
#include "util/JapaneseStudyWords.h"
#include "util/JapaneseTextWrap.h"

namespace {

// Panel geometry (padding, border, radius, tab and footer heights) comes from GUI.lookupPanelStyle().
constexpr int kMaxDepth = 6;
constexpr int kMaxKanjiPages = 4;
constexpr int kScanChars = WordLookup::MAX_CONJUGATION_CHARS + 4;
// Text scales (8.8): the reading over the headword, examples' translations, tag chips.
constexpr uint16_t kReadingScale = 160;
constexpr uint16_t kSmallScale = 205;
constexpr uint16_t kChipScale = 175;
constexpr int kPitchRoom = 4;
constexpr int kMinTabW = 72;
constexpr int kTabArrowW = 22;
// The Save button beside the headword, and the bookmark drawn in it.
constexpr int kBookmarkW = 20;
constexpr int kBookmarkH = 28;
constexpr int kBookmarkNotch = 8;
constexpr unsigned long kSaveHoldMs = 700;
// Sideways movement that makes a touch on the panel a slide. A tap rolls less than this.
constexpr int kSlideMinPx = 30;
constexpr char kEntrySep[] = "\n\n---\n";
constexpr char kOpenLenticular[] = "\xE3\x80\x90";   // 【
constexpr char kCloseLenticular[] = "\xE3\x80\x91";  // 】
// The result a stacked panel returns when the reader should close every panel.
constexpr uint8_t kCloseAll = 1;

bool isJapaneseCodepoint(const uint32_t cp) {
  return (cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x4E00 && cp <= 0x9FFF) ||
         (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFF66 && cp <= 0xFF9F) || cp == 0x3005 || cp == 0x3006;
}

bool containsJapanese(const std::string& text) {
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    if (isJapaneseCodepoint(cp) && cp != 0x30FC) return true;
  }
  return false;
}

uint32_t textHash(const std::string& text) {
  uint32_t hash = 2166136261U;
  for (const char c : text) {
    hash ^= static_cast<uint8_t>(c);
    hash *= 16777619U;
  }
  return hash;
}

bool isKanaOnly(const std::string& text) {
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  bool any = false;
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    if (!(cp >= 0x3041 && cp <= 0x30FF)) return false;
    any = true;
  }
  return any;
}

// Small kana join the mora before them.
bool isSmallKana(const uint32_t cp) {
  switch (cp) {
    case 0x3083:
    case 0x3085:
    case 0x3087:
    case 0x3041:
    case 0x3043:
    case 0x3045:
    case 0x3047:
    case 0x3049:
    case 0x308E:
    case 0x30E3:
    case 0x30E5:
    case 0x30E7:
    case 0x30A1:
    case 0x30A3:
    case 0x30A5:
    case 0x30A7:
    case 0x30A9:
    case 0x30EE:
      return true;
    default:
      return false;
  }
}

std::vector<std::string> splitMorae(const std::string& kana) {
  std::vector<std::string> morae;
  const auto* p = reinterpret_cast<const unsigned char*>(kana.c_str());
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    char utf8[5] = {};
    utf8AppendCodepoint(utf8, cp);
    if (isSmallKana(cp) && !morae.empty()) {
      morae.back() += utf8;
    } else {
      morae.emplace_back(utf8);
    }
  }
  return morae;
}

// High or low pitch of mora i for a downstep after mora `drop` (0 = heiban: no downstep).
bool moraIsHigh(const int i, const int drop) {
  if (drop == 0) return i >= 1;
  if (drop == 1) return i == 0;
  return i >= 1 && i < drop;
}

void trimSpaces(std::string& s) {
  size_t a = 0;
  while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
  size_t b = s.size();
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
  s = s.substr(a, b - a);
}

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

// The sources a converted entry credits on its last line ("JMdict | Tatoeba"): not part of the entry.
bool isCreditLine(const std::string& line) {
  static const char* const kSources[] = {"JMdict", "JMnedict", "Tatoeba", "Jitendex", "KANJIDIC"};
  size_t i = 0;
  bool any = false;
  while (i < line.size()) {
    while (i < line.size() && (line[i] == ' ' || line[i] == '|')) ++i;
    if (i >= line.size()) break;
    bool matched = false;
    for (const char* source : kSources) {
      const size_t n = strlen(source);
      if (line.compare(i, n, source) == 0) {
        i += n;
        matched = any = true;
        break;
      }
    }
    if (!matched) return false;
  }
  return any;
}

// "[5-dan] [transitive]": a line of nothing but bracketed tags.
bool parseTagLine(const std::string& line, std::vector<std::string>& tags) {
  if (line.empty() || line[0] != '[') return false;
  std::vector<std::string> found;
  size_t i = 0;
  while (i < line.size()) {
    if (line[i] == ' ') {
      ++i;
      continue;
    }
    if (line[i] != '[') return false;
    const size_t close = line.find(']', i);
    if (close == std::string::npos) return false;
    found.push_back(line.substr(i + 1, close - i - 1));
    i = close + 1;
  }
  tags = std::move(found);
  return !tags.empty();
}

// Parses one entry of the converter's text format: a 【reading】｛furigana｝｟pitch｠ line, then
// senses made of a tag line, "•" glosses and example/remark lines.
// A merged dictionary names each entry's source on a first line led by U+E001.
void takeSourceLine(std::string& body, std::string& source) {
  static constexpr char kSourceMarker[] = "\xEE\x80\x81";
  while (!body.empty() && (body.front() == '\n' || body.front() == ' ')) body.erase(0, 1);
  if (!startsWith(body, kSourceMarker)) return;
  const size_t end = body.find('\n');
  source = body.substr(3, end == std::string::npos ? std::string::npos : end - 3);
  trimSpaces(source);
  body = end == std::string::npos ? std::string() : body.substr(end + 1);
}

// Lines grammar dictionaries carry for a web browser: search and source links.
bool isLinkLine(const std::string& line) {
  return line.find("google.com/") != std::string::npos || line.find("neocities.org") != std::string::npos ||
         line.find("http://") != std::string::npos || line.find("https://") != std::string::npos;
}

// A grammar entry (DOJG, Donna): an optional "文法項目 | くらい | 基本" header, a heading line such as
// ている〈進行・継続〉, then sections ([解説], [例文A], 接続) of explanation and example lines.
JapaneseLookupActivity::Entry parseGrammarEntry(const std::string& text, const std::string& headword,
                                                const std::string& source) {
  JapaneseLookupActivity::Entry entry;
  entry.grammar = true;
  entry.source = source;
  entry.headword = headword;
  std::string body = text;
  takeSourceLine(body, entry.source);
  JapaneseLookupActivity::Sense* section = nullptr;
  const auto newSection = [&](std::string name) -> JapaneseLookupActivity::Sense& {
    entry.senses.emplace_back();
    section = &entry.senses.back();
    if (!name.empty()) section->tags.push_back(std::move(name));
    return *section;
  };
  size_t start = 0;
  bool content = false;
  while (start <= body.size()) {
    size_t end = body.find('\n', start);
    if (end == std::string::npos) end = body.size();
    std::string line = body.substr(start, end - start);
    start = end + 1;
    trimSpaces(line);
    if (!line.empty() && !isLinkLine(line)) {
      if (startsWith(line, "\xE6\x96\x87\xE6\xB3\x95\xE9\xA0\x85\xE7\x9B\xAE")) {  // 文法項目 | X | level
        const size_t lastBar = line.rfind('|');
        std::string level = lastBar == std::string::npos ? std::string() : line.substr(lastBar + 1);
        trimSpaces(level);
        if (!level.empty()) newSection(level);
      } else if (!content && entry.reading.empty() && startsWith(line, kOpenLenticular)) {
        const size_t close = line.find(kCloseLenticular);
        if (close != std::string::npos) entry.reading = line.substr(3, close - 3);
      } else if (line.size() > 2 && line.front() == '[' && line.back() == ']' &&
                 line.find(']') == line.size() - 1) {
        newSection(line.substr(1, line.size() - 2));
      } else if (line == "\xE6\x8E\xA5\xE7\xB6\x9A") {  // 接続
        newSection(line);
      } else if (!content && (line == entry.reading || line == headword)) {
        // The heading repeats the reading or the headword: already in the header.
      } else if (!content && entry.subtitle.empty() && line.find("\xE3\x80\x88") != std::string::npos) {  // 〈
        entry.subtitle = line;
      } else {
        (section ? *section : newSection("")).notes.push_back(line);
        content = true;
      }
    }
    if (end >= body.size()) break;
  }
  return entry;
}

JapaneseLookupActivity::Entry parseEntry(const std::string& text, std::string headword, const std::string& source) {
  JapaneseLookupActivity::Entry entry;
  entry.source = source;
  std::string body = text;
  takeSourceLine(body, entry.source);
  // Another headword the same text can be: "→ 分かつ" heads its own entry.
  if (startsWith(body, "\xE2\x86\x92 ")) {
    const size_t end = body.find('\n');
    headword = body.substr(4, end == std::string::npos ? std::string::npos : end - 4);
    trimSpaces(headword);
    body = end == std::string::npos ? std::string() : body.substr(end + 1);
  }
  entry.headword = headword;
  JapaneseLookupActivity::Sense* sense = nullptr;
  const auto newSense = [&]() -> JapaneseLookupActivity::Sense& {
    entry.senses.emplace_back();
    sense = &entry.senses.back();
    return *sense;
  };
  size_t start = 0;
  bool blankBefore = false;
  while (start <= body.size()) {
    size_t end = body.find('\n', start);
    if (end == std::string::npos) end = body.size();
    std::string line = body.substr(start, end - start);
    start = end + 1;
    trimSpaces(line);
    if (line.empty()) {
      blankBefore = true;
    } else if (isCreditLine(line)) {
      blankBefore = false;
    } else {
      if (entry.reading.empty() && entry.senses.empty() && startsWith(line, kOpenLenticular)) {
        const size_t close = line.find(kCloseLenticular);
        if (close != std::string::npos) {
          entry.reading = line.substr(3, close - 3);
          const size_t pitchOpen = line.find("\xEF\xBD\x9F", close);  // ｟
          if (pitchOpen != std::string::npos) entry.pitch = atoi(line.c_str() + pitchOpen + 3);
          continue;
        }
      }
      std::string rest = line;
      bool bullet = false;
      if (startsWith(rest, "\xE3\x83\xBB") || startsWith(rest, "\xE2\x80\xA2")) {  // ・ •
        rest = rest.substr(3);
        trimSpaces(rest);
        bullet = true;
      }
      std::vector<std::string> tags;
      if (parseTagLine(rest, tags)) {
        auto& s = (sense && sense->glosses.empty() && sense->tags.empty()) ? *sense : newSense();
        s.tags = std::move(tags);
      } else if (bullet) {
        // A blank line before a gloss starts the next sense of the same word class.
        const bool nextSense = blankBefore && sense && (!sense->glosses.empty() || !sense->notes.empty());
        (sense && !nextSense ? *sense : newSense()).glosses.push_back(rest);
      } else if (rest.size() > 3 && rest[0] >= '1' && rest[0] <= '9' &&
                 (rest[1] == '.' || (rest[1] >= '0' && rest[1] <= '9' && rest[2] == '.'))) {
        const size_t dot = rest.find('.');
        std::string gloss = rest.substr(dot + 1);
        trimSpaces(gloss);
        newSense().glosses.push_back(gloss);
      } else {
        (sense ? *sense : newSense()).notes.push_back(rest);
      }
      blankBefore = false;
    }
    if (end >= body.size()) break;
  }
  return entry;
}

}  // namespace

JapaneseLookupActivity::JapaneseLookupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                               std::string scanText, const uint32_t precedingCp, const int fontId,
                                               const int tapY, std::string bookReading, const int depth,
                                               std::string dictionaryFontFamily, const uint8_t dictionaryFontPointSize,
                                               JapaneseLookupContext context)
    : Activity("JapaneseLookup", renderer, mappedInput),
      context_(std::move(context)),
      scanText_(std::move(scanText)),
      precedingCp_(precedingCp),
      fontId_(fontId),
      tapY_(tapY),
      bookReading_(std::move(bookReading)),
      depth_(depth),
      dictionaryFontFamily_(std::move(dictionaryFontFamily)),
      dictionaryFontPointSize_(dictionaryFontPointSize) {}

// The Dictionary Font and Dictionary Font Size settings, as CrossInk's own definition popup applies
// them: the family at that size, or the reading family at that size, or the reading font as is.
void JapaneseLookupActivity::activateFont() {
  if (dictionaryFontFamily_.empty() && dictionaryFontPointSize_ == 0) {
    // The reading font as is, borrowing the UI Fallback Font for anything it lacks.
    attachedFallback_ = filenameFontSystem.attachTo(renderer, fontId_);
    return;
  }
  const DictionaryFontActivation activation =
      sdFontSystem.activateDictionaryFont(renderer, dictionaryFontFamily_.c_str(), dictionaryFontPointSize_);
  if (activation.fontId != 0) fontId_ = activation.fontId;
  usingDictionaryFont_ = activation.usingDictionaryFont;
  LOG_DBG("JPL", "Definition font %s %u pt -> id %d (%s)", dictionaryFontFamily_.c_str(),
          static_cast<unsigned>(dictionaryFontPointSize_), fontId_, usingDictionaryFont_ ? "dictionary" : "reader");
}

bool JapaneseLookupActivity::startsWithJapanese(const std::string& text) {
  if (text.empty()) return false;
  const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
  return isJapaneseCodepoint(utf8NextCodepoint(&p));
}

void JapaneseLookupActivity::onEnter() {
  Activity::onEnter();
  entries_.clear();
  entryIndex_ = 0;
  screen_ = 0;
  laidOutPanel_ = inheritedPanel_;
  forgetLayouts();
  drag_ = {};
  panelShown_ = false;
  {
    // Loading the font and searching take a while: say so, in the place the panel will cover.
    RenderLock lock(*this);
    if (!laidOutPanel_) layoutPanel();
    showNotice(tr(STR_JP_LOOKING_UP));
  }
  activateFont();
  if (DictIndex::isAvailable()) {
    lookUp();
    fitPanelAroundWord();
    updateSaved();
  } else {
    LOG_INF("JPL", "No Japanese dictionary at %s", DictIndex::vocabIdxPath());
  }
  DictIndex::releaseCaches();
  requestUpdate();
}

void JapaneseLookupActivity::onExit() {
  finishNotice();  // the caller holds the render lock
  // The reader redraws its page with the reading font; a stacked parent re-activates its own font.
  if (usingDictionaryFont_) sdFontSystem.restoreReaderFont(renderer);
  if (attachedFallback_) filenameFontSystem.detach(renderer);
  usingDictionaryFont_ = false;
  attachedFallback_ = false;
  DictIndex::releaseCaches();
  entries_.clear();
  entries_.shrink_to_fit();
  lines_.clear();
  lines_.shrink_to_fit();
  runs_.clear();
  forgetLayouts();
  Activity::onExit();
}

void JapaneseLookupActivity::addEntriesFrom(const std::string& definition, const std::string& headword,
                                            const std::string& source, const bool grammar) {
  size_t start = 0;
  while (start < definition.size()) {
    size_t end = definition.find(kEntrySep, start);
    if (end == std::string::npos) end = definition.size();
    const std::string chunk = definition.substr(start, end - start);
    start = end + sizeof(kEntrySep) - 1;
    // One dictionary entry is indexed once per spelling (暗い, 冥い read くらい), so the same text can
    // arrive several times: show it once.
    const uint32_t hash = textHash(chunk);
    if (std::find(seenHashes_.begin(), seenHashes_.end(), hash) != seenHashes_.end()) continue;
    seenHashes_.push_back(hash);
    Entry entry = grammar ? parseGrammarEntry(chunk, headword, source) : parseEntry(chunk, headword, source);
    if (!entry.senses.empty() || !entry.reading.empty()) entries_.push_back(std::move(entry));
    if (end >= definition.size()) break;
  }
}

void JapaneseLookupActivity::lookUp() {
  seenHashes_.clear();
  WordLookupResult result;
  if (!WordLookup::lookup(scanText_, 0, result, true, precedingCp_) || result.entry.definition.empty()) {
    LOG_INF("JPL", "No entry for lookup text");
    return;
  }
  const std::string headword = result.entry.headword;
  const std::string surface = scanText_.substr(0, std::min(result.matchLength, scanText_.size()));
  const uint8_t found = result.entry.sourceDict ? result.entry.sourceDict : DictIndex::DICT_JMDICT;
  // The dictionaries the reader turned off in Settings > Reader > Japanese Dictionaries, and their order.
  JapaneseDictionaryConfig config;
  config.load();
  const std::string foundName = found == DictIndex::DICT_NAMES     ? JapaneseDictionaryConfig::namesName()
                                : found == DictIndex::DICT_GRAMMAR ? JapaneseDictionaryConfig::grammarName()
                                                                   : JapaneseDictionaryConfig::vocabName();
  addEntriesFrom(result.entry.definition, headword, foundName, found == DictIndex::DICT_GRAMMAR);

  // The same headword in the other dictionaries, each on pages of its own.
  struct Other {
    uint8_t dict;
    const char* idx;
    const char* dat;
    const char* name;
  };
  const std::string grammarName = JapaneseDictionaryConfig::grammarName();
  const std::string namesName = JapaneseDictionaryConfig::namesName();
  const Other others[] = {
      {DictIndex::DICT_GRAMMAR, DictIndex::grammarIdxPath(), DictIndex::grammarDatPath(), grammarName.c_str()},
      {DictIndex::DICT_NAMES, DictIndex::namesIdxPath(), DictIndex::namesDatPath(), namesName.c_str()},
  };
  for (const auto& other : others) {
    if (other.dict == found) continue;
    // A hidden names dictionary is not searched at all; a merged grammar file holds several
    // dictionaries, so it is read and its entries filtered by their own names below.
    if (other.dict == DictIndex::DICT_NAMES && !config.enabled(other.name)) continue;
    DictEntry extra;
    if (DictIndex::lookupInFile(headword.c_str(), other.idx, other.dat, extra) && !extra.definition.empty()) {
      addEntriesFrom(extra.definition, headword, other.name, other.dict == DictIndex::DICT_GRAMMAR);
    }
  }

  // One page for each kanji of the word, when a kanji dictionary is installed and shown.
  const auto* p = reinterpret_cast<const unsigned char*>(headword.c_str());
  int kanjiPages = config.enabled(JapaneseDictionaryConfig::kanjiName()) ? 0 : kMaxKanjiPages;
  while (const uint32_t cp = utf8NextCodepoint(&p)) {
    if (kanjiPages >= kMaxKanjiPages || cp < 0x3400) continue;
    char utf8[5] = {};
    utf8AppendCodepoint(utf8, cp);
    DictEntry kanji;
    if (!DictIndex::lookupKanji(utf8, kanji) || kanji.definition.empty()) continue;
    Entry entry = parseEntry(kanji.definition, utf8, JapaneseDictionaryConfig::kanjiName());
    entry.kanji = true;
    entries_.push_back(std::move(entry));
    ++kanjiPages;
  }

  // Hidden dictionaries drop out; the rest follow the configured order (each dictionary's own
  // entries keep their order).
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                [&](const Entry& e) { return !config.enabled(e.source); }),
                 entries_.end());
  std::stable_sort(entries_.begin(), entries_.end(),
                   [&](const Entry& a, const Entry& b) { return config.rank(a.source) < config.rank(b.source); });
  // Keep each dictionary's entries together (unlisted dictionaries share a rank), one tab each.
  for (size_t i = 1; i < entries_.size(); ++i) {
    size_t after = i;
    while (after > 0 && entries_[after - 1].source != entries_[i].source) --after;
    if (after > 0 && after < i) std::rotate(entries_.begin() + after, entries_.begin() + i, entries_.begin() + i + 1);
  }
  matchedText_ = surface;
  if (!entries_.empty()) {
    if (surface != headword) entries_.front().surface = surface;
    // The book's own furigana, when the dictionary reads the word differently.
    if (!bookReading_.empty() && entries_.front().reading != bookReading_) {
      entries_.front().bookReading = bookReading_;
    }
  }
  buildTabs();
  LOG_DBG("JPL", "%s: %u entries", headword.c_str(), static_cast<unsigned>(entries_.size()));
}

void JapaneseLookupActivity::buildTabs() {
  tabs_.clear();
  for (int i = 0; i < static_cast<int>(entries_.size()); ++i) {
    const Entry& entry = entries_[static_cast<size_t>(i)];
    if (tabs_.empty() || entries_[static_cast<size_t>(tabs_.back().first)].source != entry.source) {
      tabs_.push_back({entry.source, i, 0});
    }
    ++tabs_.back().count;
  }
  firstTab_ = 0;
}

int JapaneseLookupActivity::tabOf(const int entry) const {
  for (int t = static_cast<int>(tabs_.size()) - 1; t > 0; --t) {
    if (entry >= tabs_[static_cast<size_t>(t)].first) return t;
  }
  return 0;
}

void JapaneseLookupActivity::showTab(const int tab) {
  if (tab < 0 || tab >= static_cast<int>(tabs_.size())) return;
  showEntry(tabs_[static_cast<size_t>(tab)].first, 0);
}

void JapaneseLookupActivity::updateSaved() {
  saved_ = false;
  if (!context_.canSave || entries_.empty()) return;
  const Entry& entry = entries_[static_cast<size_t>(entryIndex_)];
  saved_ = JapaneseStudyWords::contains(entry.headword, entry.reading);
}

void JapaneseLookupActivity::saveWord() {
  if (!context_.canSave || entries_.empty()) return;
  const Entry& entry = entries_[static_cast<size_t>(entryIndex_)];
  JapaneseStudyWord word;
  const time_t now = time(nullptr);
  word.time = now > 0 ? static_cast<uint32_t>(now) : 0;
  word.headword = entry.headword;
  word.reading = entry.reading;
  word.surface = matchedText_;
  // The first sense; a grammar entry is summed up by its heading or first section line.
  if (!entry.senses.empty()) {
    for (const auto& gloss : entry.senses.front().glosses) {
      if (!word.meaning.empty()) word.meaning += "; ";
      word.meaning += gloss;
    }
    if (word.meaning.empty() && !entry.senses.front().notes.empty()) word.meaning = entry.senses.front().notes.front();
  }
  if (word.meaning.empty()) word.meaning = entry.subtitle;
  word.dictionary = entry.source;
  word.sentence = context_.sentence;
  word.book = context_.bookTitle;
  switch (JapaneseStudyWords::add(word)) {
    case JapaneseStudyWords::AddResult::Added:
      saved_ = true;
      notice_.clear();
      break;
    case JapaneseStudyWords::AddResult::AlreadySaved:
      saved_ = true;
      notice_ = tr(STR_JP_WORD_ALREADY_SAVED);
      break;
    case JapaneseStudyWords::AddResult::Full:
      notice_ = tr(STR_JP_STUDY_LIST_FULL);
      break;
    case JapaneseStudyWords::AddResult::Failed:
      notice_ = tr(STR_JP_SAVE_FAILED);
      break;
  }
  requestUpdate();
}

std::string JapaneseLookupActivity::chromeText() const {
  std::string text;
  for (const auto& tab : tabs_) text += tab.label;
  if (!entries_.empty()) {
    const Entry& entry = entries_[static_cast<size_t>(entryIndex_)];
    text += entry.headword + entry.reading + entry.surface;
  }
  text += "\xE2\x80\xA6\xE2\x80\xB9\xE2\x80\xBA";  // … ‹ ›
  return text;
}

void JapaneseLookupActivity::drawTabs() {
  const int count = static_cast<int>(tabs_.size());
  tabRects_.assign(static_cast<size_t>(count), PanelRect{});
  const int top = panel_.y + ps_.border;
  closeRect_ = {panel_.x + panel_.width - ps_.border - ps_.tabH, top, ps_.tabH, ps_.tabH};
  const int cross = 13;
  renderer.drawLine(closeRect_.x + cross, top + cross, closeRect_.x + ps_.tabH - cross, top + ps_.tabH - cross, 2,
                    true);
  renderer.drawLine(closeRect_.x + cross, top + ps_.tabH - cross, closeRect_.x + ps_.tabH - cross, top + cross, 2,
                    true);

  int left = panel_.x + ps_.border;
  int available = panel_.width - 2 * ps_.border - ps_.tabH;
  const bool overflow = count > available / kMinTabW;
  if (overflow) {
    left += kTabArrowW;
    available -= 2 * kTabArrowW;
  }
  const int visible = std::max(1, std::min(count, available / kMinTabW));
  const int active = tabOf(entryIndex_);
  firstTab_ = std::clamp(firstTab_, std::max(0, active - visible + 1), active);
  firstTab_ = std::min(firstTab_, std::max(0, count - visible));
  const int tabW = available / visible;
  const int textY = top + (ps_.tabH - renderer.getLineHeight(fontId_) * kChipScale / 256) / 2;
  for (int slot = 0; slot < visible && firstTab_ + slot < count; ++slot) {
    const int index = firstTab_ + slot;
    const PanelRect rect{left + slot * tabW, top, tabW, ps_.tabH};
    tabRects_[static_cast<size_t>(index)] = rect;
    // The open tab is marked by bold text over a short bar.
    const auto style = index == active ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    std::string label = tabs_[static_cast<size_t>(index)].label;
    std::string shown = label;
    while (!label.empty() && renderer.getTextWidthScaled(fontId_, shown.c_str(), kChipScale, style) > tabW - 16) {
      utf8RemoveLastChar(label);
      shown = label + "\xE2\x80\xA6";
    }
    const int textW = renderer.getTextWidthScaled(fontId_, shown.c_str(), kChipScale, style);
    renderer.drawTextScaled(fontId_, rect.x + (tabW - textW) / 2, textY, shown.c_str(), kChipScale, true, style);
    if (index == active) {
      const int barW = std::min(tabW - 8, textW + 16);
      renderer.fillRoundedRect(rect.x + (tabW - barW) / 2, rect.y + ps_.tabH - ps_.activeBarH - 1, barW, ps_.activeBarH,
                               ps_.activeBarH / 2, Color::Black);
    }
  }
  if (overflow) {
    if (firstTab_ > 0) renderer.drawTextScaled(fontId_, panel_.x + 8, textY, "\xE2\x80\xB9", kChipScale, true);
    if (firstTab_ + visible < count) {
      renderer.drawTextScaled(fontId_, closeRect_.x - kTabArrowW + 6, textY, "\xE2\x80\xBA", kChipScale, true);
    }
  }
  renderer.drawLine(panel_.x + ps_.pad, top + ps_.tabH, panel_.x + panel_.width - ps_.pad, top + ps_.tabH, true);
}

void JapaneseLookupActivity::drawFooter() {
  const int left = panel_.x + ps_.pad;
  const int top = panel_.y + panel_.height - ps_.footerH;
  const int textY = top + (ps_.footerH - renderer.getLineHeight(SMALL_FONT_ID)) / 2;
  const bool more = static_cast<size_t>(screen_) + 1 < screenStarts_.size();
  moreRect_ = {};
  if (ps_.footerLabel) {
    renderer.drawLine(left, top, panel_.x + panel_.width - ps_.pad, top, true);
    int labelEnd = left;
    if (more) {
      const int ty = top + ps_.footerH / 2 - 4;
      const int xs[] = {left, left + 12, left + 6};
      const int ys[] = {ty, ty, ty + 8};
      renderer.fillPolygon(xs, ys, 3, true);
      renderer.drawText(SMALL_FONT_ID, left + 20, textY, tr(STR_MORE), true);
      labelEnd = left + 20 + renderer.getTextWidth(SMALL_FONT_ID, tr(STR_MORE));
      // At least 44 px wide and as high as the footer.
      moreRect_ = {panel_.x + ps_.border, top, std::max(44, labelEnd + ps_.pad - panel_.x - ps_.border), ps_.footerH};
    }
    if (depth_ > 0) {
      const int dotsW = depth_ * 8 - 4;
      const int dotsX = panel_.x + (panel_.width - dotsW) / 2;
      for (int d = 0; d < depth_; ++d) renderer.fillRect(dotsX + d * 8, top + ps_.footerH / 2 - 2, 4, 4, true);
    }
    if (!tabs_.empty()) {
      const Tab& tab = tabs_[static_cast<size_t>(tabOf(entryIndex_))];
      if (tab.count > 1) {
        char position[16];
        snprintf(position, sizeof(position), "%d/%d", entryIndex_ - tab.first + 1, tab.count);
        const int w = renderer.getTextWidth(SMALL_FONT_ID, position);
        renderer.drawText(SMALL_FONT_ID, panel_.x + panel_.width - ps_.pad - w, textY, position, true);
      }
    }
    return;
  }
  if (more) {
    // A small downward triangle: more of this entry on the next screen.
    const int ty = top + ps_.footerH / 2 - 4;
    const int xs[] = {left, left + 12, left + 6};
    const int ys[] = {ty, ty, ty + 8};
    renderer.fillPolygon(xs, ys, 3, true);
  }
  if (depth_ > 0) {
    // Stacked lookups: one dot per panel underneath.
    for (int d = 0; d < depth_; ++d) renderer.fillRect(left + 24 + d * 8, top + ps_.footerH / 2 - 2, 4, 4, true);
  }
  // A message about saving, else the entry's place within its tab.
  char position[16] = "";
  if (!tabs_.empty()) {
    const Tab& tab = tabs_[static_cast<size_t>(tabOf(entryIndex_))];
    if (tab.count > 1) snprintf(position, sizeof(position), "%d/%d", entryIndex_ - tab.first + 1, tab.count);
  }
  const int centreLeft = left + 24 + kMaxDepth * 8;
  const int centreRight = panel_.x + panel_.width - ps_.pad;
  const std::string shown = renderer.truncatedText(SMALL_FONT_ID, notice_.empty() ? position : notice_.c_str(),
                                                   std::max(1, centreRight - centreLeft));
  const int shownW = renderer.getTextWidth(SMALL_FONT_ID, shown.c_str());
  renderer.drawText(SMALL_FONT_ID, centreLeft + (centreRight - centreLeft - shownW) / 2, textY, shown.c_str(), true);
}

// inktea: a message about saving as a standard notification card (white, 2 px frame, 8 px white halo) with a
// check or problem glyph, near the bottom of the body. The footer carries no message.
void JapaneseLookupActivity::drawNoticeCard() {
  const bool good = notice_ == tr(STR_JP_WORD_ALREADY_SAVED);
  const freeink::Icon& icon = good ? icon_ik_check_28 : icon_ik_problem_28;
  constexpr int kHalo = 8;
  constexpr int kPadX = 20;
  constexpr int kPadY = 12;
  constexpr int kGap = 10;
  const int maxText = panel_.width - 2 * (ps_.pad + kHalo + kPadX) - icon.w - kGap;
  const std::string shown = renderer.truncatedText(UI_12_FONT_ID, notice_.c_str(), std::max(1, maxText));
  const int textW = renderer.getTextWidth(UI_12_FONT_ID, shown.c_str());
  const int textH = renderer.getLineHeight(UI_12_FONT_ID);
  const int w = 2 * kPadX + icon.w + kGap + textW;
  const int h = std::max<int>(icon.h, textH) + 2 * kPadY;
  const int x = panel_.x + (panel_.width - w) / 2;
  const int y = std::max(bodyTop_, bodyBottom_ - h - 40);
  renderer.fillRoundedRect(x - ps_.border - kHalo, y - ps_.border - kHalo, w + 2 * (ps_.border + kHalo),
                           h + 2 * (ps_.border + kHalo), ps_.panelRadius + ps_.border + kHalo, Color::White);
  renderer.fillRoundedRect(x, y, w, h, ps_.panelRadius, Color::White);
  renderer.drawRoundedRect(x, y, w, h, ps_.border, ps_.panelRadius, true);
  drawLucideIcon(renderer, icon, x + kPadX, y + (h - icon.h) / 2);
  renderer.drawText(UI_12_FONT_ID, x + kPadX + icon.w + kGap, y + (h - textH) / 2, shown.c_str(), true);
}

// inktea: nothing found. A short card keeps the page above it readable: the looked-up text, then a problem glyph
// and the message.
void JapaneseLookupActivity::drawCompactEmpty() {
  const char* message = DictIndex::isAvailable() ? tr(STR_JP_NO_ENTRY) : tr(STR_JP_DICT_NOT_INSTALLED);
  std::string shown;
  const auto* p = reinterpret_cast<const unsigned char*>(scanText_.c_str());
  for (int n = 0; n < 6; ++n) {
    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp) break;
    utf8AppendCodepoint(cp, shown);
  }
  const int lineH = renderer.getLineHeight(fontId_);
  const int messageH = renderer.getLineHeight(UI_12_FONT_ID);
  const freeink::Icon& icon = icon_ik_problem_28;
  const int rowH = std::max<int>(icon.h, messageH);
  const int newH = ps_.border + 2 * ps_.pad + lineH + ps_.pad + rowH + 2 * ps_.pad;
  const int screenH = renderer.getScreenHeight();
  const bool atBottom = panel_.y + panel_.height / 2 > screenH / 2;
  if (atBottom) panel_.y += panel_.height - newH;
  panel_.height = newH;
  renderer.fillRoundedRect(panel_.x, panel_.y, panel_.width, panel_.height, ps_.panelRadius, Color::White);
  renderer.drawRoundedRect(panel_.x, panel_.y, panel_.width, panel_.height, ps_.border, ps_.panelRadius, true);
  const int left = panel_.x + 2 * ps_.pad;
  int y = panel_.y + ps_.border + ps_.pad + ps_.pad;
  // The close mark keeps a 44 px square; any tap closes an empty panel.
  closeRect_ = {panel_.x + panel_.width - ps_.border - ps_.tabH, panel_.y + ps_.border, ps_.tabH, ps_.tabH};
  const int cross = 13;
  renderer.drawLine(closeRect_.x + cross, closeRect_.y + cross, closeRect_.x + ps_.tabH - cross,
                    closeRect_.y + ps_.tabH - cross, 2, true);
  renderer.drawLine(closeRect_.x + cross, closeRect_.y + ps_.tabH - cross, closeRect_.x + ps_.tabH - cross,
                    closeRect_.y + cross, 2, true);
  renderer.ensureSdCardFontReady(fontId_, shown.c_str(), 0x03);
  renderer.drawText(fontId_, left, y, shown.c_str(), true, EpdFontFamily::BOLD);
  y += lineH + ps_.pad;
  drawLucideIcon(renderer, icon, left, y + (rowH - icon.h) / 2);
  const int textX = left + icon.w + 10;
  const std::string text = renderer.truncatedText(UI_12_FONT_ID, message, panel_.x + panel_.width - ps_.pad - textX);
  renderer.drawText(UI_12_FONT_ID, textX, y + (rowH - messageH) / 2, text.c_str(), true);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void JapaneseLookupActivity::layoutPanel() {
  const int screenW = renderer.getScreenWidth();
  const int screenH = renderer.getScreenHeight();
  int insetTop = 0, insetRight = 0, insetBottom = 0, insetLeft = 0;
  renderer.getOrientedViewableTRBL(&insetTop, &insetRight, &insetBottom, &insetLeft);
  panel_.x = insetLeft + ps_.margin;
  panel_.width = screenW - insetLeft - insetRight - 2 * ps_.margin;
  panel_.height = (screenH - insetTop - insetBottom) * 3 / 5;
  // The panel takes the half of the screen away from the tapped word, so the word stays visible.
  panel_.y = tapY_ > screenH / 2 ? insetTop + ps_.margin : screenH - insetBottom - ps_.margin - panel_.height;
  laidOutPanel_ = true;
}

void JapaneseLookupActivity::wrapText(const std::string& text, const int width, const uint16_t scale,
                                      const Line::Kind kind, const int indent) {
  const int lineH = renderer.getLineHeight(fontId_) * scale / 256;
  const auto measure = [&](const std::string& s) {
    return scale == 256 ? renderer.getTextWidth(fontId_, s.c_str())
                        : renderer.getTextWidthScaled(fontId_, s.c_str(), scale);
  };
  const int maxWidth = std::max(1, width - indent);
  const auto emit = [&](std::string s) {
    Line line;
    line.kind = kind;
    line.indent = indent;
    line.height = lineH;
    line.text = std::move(s);
    lines_.push_back(std::move(line));
  };
  JapaneseTextWrap::wrap(text, maxWidth, measure, isJapaneseCodepoint, emit);
}

void JapaneseLookupActivity::layoutEntry() {
  lines_.clear();
  const Entry& entry = entries_[static_cast<size_t>(entryIndex_)];
  const int width = panel_.width - 2 * ps_.pad;
  const int numberIndent = renderer.getTextWidth(fontId_, "00.", EpdFontFamily::BOLD);
  const bool numbered = entry.senses.size() > 1 && !entry.grammar;
  const int chipH = renderer.getLineHeight(fontId_) * kChipScale / 256 + 6;

  // Everything on the page is measured first, so its glyphs are loaded before wrapping.
  std::string all = chromeText() + entry.bookReading + entry.subtitle;
  for (const auto& sense : entry.senses) {
    for (const auto& s : sense.glosses) all += s;
    for (const auto& s : sense.notes) all += s;
    for (const auto& s : sense.tags) all += s;
  }
  renderer.ensureSdCardFontReady(fontId_, all.c_str(), 0x03);

  if (!entry.subtitle.empty()) wrapText(entry.subtitle, width, 256, Line::Kind::Heading, 0);
  if (!entry.bookReading.empty()) {
    std::string text = tr(STR_JP_IN_THIS_BOOK);
    text += " ";
    text += entry.bookReading;
    wrapText(text, width, kSmallScale, Line::Kind::Small, 0);
  }
  for (size_t i = 0; i < entry.senses.size(); ++i) {
    const Sense& sense = entry.senses[i];
    // A sense with tags gets a head line (number and chips); without tags its number goes beside
    // the first gloss instead of on a line of its own.
    const bool headLine = !sense.tags.empty();
    if (headLine) {
      Line head;
      head.kind = Line::Kind::SenseHead;
      head.height = chipH;
      if (numbered) head.text = std::to_string(i + 1) + ".";
      head.chips = sense.tags;
      lines_.push_back(std::move(head));
    }
    const int indent = numbered ? numberIndent : 0;
    std::string glosses;
    for (const auto& g : sense.glosses) {
      if (!glosses.empty()) glosses += "; ";
      glosses += g;
    }
    const size_t firstGloss = lines_.size();
    if (!glosses.empty()) wrapText(glosses, width, 256, Line::Kind::Text, indent);
    if (numbered && !headLine && firstGloss < lines_.size()) lines_[firstGloss].label = std::to_string(i + 1) + ".";
    // Examples: the Japanese sentence at body size, its translation smaller below it.
    // Grammar sections run the full width; word senses indent their examples.
    const int noteIndent = entry.grammar ? 0 : indent + numberIndent / 2;
    for (const auto& note : sense.notes) {
      if (containsJapanese(note) && !startsWith(note, "\xE2\x86\x92")) {  // not a "→ Note" remark
        wrapText(note, width, 256, Line::Kind::Text, noteIndent);
      } else {
        wrapText(note, width, kSmallScale, Line::Kind::Small, noteIndent);
      }
    }
    if (i + 1 < entry.senses.size()) {
      Line gap;
      gap.kind = Line::Kind::Gap;
      gap.height = 6;
      lines_.push_back(std::move(gap));
    }
  }

  laidOutEntry_ = entryIndex_;
}

void JapaneseLookupActivity::splitScreens() {
  screenStarts_.clear();
  // Split into screens of the body's height; a sense head never ends a screen.
  const int bodyH = std::max(1, bodyBottom_ - bodyTop_);
  screenStarts_.push_back(0);
  int used = 0;
  for (size_t i = 0; i < lines_.size(); ++i) {
    const int h = lines_[i].height;
    if (used > 0 && used + h > bodyH) {
      size_t startAt = i;
      if (i > 0 && lines_[i - 1].kind == Line::Kind::SenseHead && i - 1 > screenStarts_.back()) startAt = i - 1;
      screenStarts_.push_back(startAt);
      used = 0;
      for (size_t k = startAt; k <= i; ++k) used += lines_[k].height;
      continue;
    }
    used += h;
  }
}

// Makes lines_ the current entry's layout: a kept one, else a new one.
void JapaneseLookupActivity::useEntryLayout() {
  if (laidOutEntry_ == entryIndex_) return;
  Layout wanted;
  for (Layout& kept : keptLayouts_) {
    if (kept.entry != entryIndex_) continue;
    wanted = std::move(kept);
    kept = {};
    break;
  }
  if (laidOutEntry_ >= 0 && lines_.size() <= kKeptLines) {
    keptLayouts_[nextLayoutSlot_] = {};
    size_t total = lines_.size();
    for (const Layout& kept : keptLayouts_) total += kept.lines.size();
    // Over the line budget, the oldest layouts go first.
    for (size_t i = 1; i < kKeptLayouts && total > kKeptLines; ++i) {
      Layout& oldest = keptLayouts_[(nextLayoutSlot_ + i) % kKeptLayouts];
      total -= oldest.lines.size();
      oldest = {};
    }
    keptLayouts_[nextLayoutSlot_] = {laidOutEntry_, std::move(lines_)};
    nextLayoutSlot_ = (nextLayoutSlot_ + 1) % kKeptLayouts;
  }
  if (wanted.entry < 0) {
    layoutEntry();
    return;
  }
  lines_ = std::move(wanted.lines);
  laidOutEntry_ = entryIndex_;
}

// After a font change, or for new entries: every layout is stale.
void JapaneseLookupActivity::forgetLayouts() {
  keptLayouts_ = {};
  nextLayoutSlot_ = 0;
  laidOutEntry_ = -1;
}

bool JapaneseLookupActivity::hasLayout(const int entry) const {
  if (laidOutEntry_ == entry) return true;
  return std::any_of(keptLayouts_.begin(), keptLayouts_.end(), [entry](const Layout& l) { return l.entry == entry; });
}

// How many of the page marks belong to the word that was found.
size_t JapaneseLookupActivity::matchedMarks() const {
  size_t chars = 0;
  const auto* p = reinterpret_cast<const unsigned char*>(matchedText_.c_str());
  while (utf8NextCodepoint(&p)) ++chars;
  return std::min(chars, context_.marks.size());
}

// A word near the middle of the screen can run under either half: move the panel to the roomier
// side of the word and shorten it to fit, unless that would leave it too small to read.
void JapaneseLookupActivity::fitPanelAroundWord() {
  const size_t count = matchedMarks();
  if (count == 0) return;
  int top = renderer.getScreenHeight();
  int bottom = 0;
  for (size_t i = 0; i < count; ++i) {
    top = std::min<int>(top, context_.marks[i].y);
    bottom = std::max<int>(bottom, context_.marks[i].y + context_.marks[i].height);
  }
  if (bottom <= panel_.y || top >= panel_.y + panel_.height) return;
  int insetTop = 0, insetRight = 0, insetBottom = 0, insetLeft = 0;
  renderer.getOrientedViewableTRBL(&insetTop, &insetRight, &insetBottom, &insetLeft);
  const int first = insetTop + ps_.margin;
  const int last = renderer.getScreenHeight() - insetBottom - ps_.margin;
  const int above = top - ps_.margin - first;
  const int below = last - bottom - ps_.margin;
  const int room = std::max(above, below);
  if (room < renderer.getScreenHeight() / 3) return;
  panel_.height = std::min(panel_.height, room);
  panel_.y = above >= below ? first : last - panel_.height;
}

// The light-gray marker of saved highlights, over the word as far as it shows on the page.
void JapaneseLookupActivity::markWord() {
  for (size_t i = 0; i < matchedMarks(); ++i) {
    const JapaneseCharMark& mark = context_.marks[i];
    const int right = std::min<int>(mark.x + mark.width, renderer.getScreenWidth());
    const int bottom = std::min<int>(mark.y + mark.height, renderer.getScreenHeight());
    // Only the ink dots, on the same grid as saved highlights.
    for (int y = (std::max<int>(0, mark.y) + 1) & ~1; y < bottom; y += 2) {
      for (int x = (std::max<int>(0, mark.x) + 1) & ~1; x < right; x += 2) renderer.drawPixel(x, y);
    }
  }
}

// A small rounded message in the middle of the panel's place. Where the panel can refresh by
// itself, this returns at once so the work it announces runs meanwhile. Call under RenderLock.
void JapaneseLookupActivity::showNotice(const char* message) {
  finishNotice();
  const int textW = renderer.getTextWidth(UI_12_FONT_ID, message);
  const int textH = renderer.getLineHeight(UI_12_FONT_ID);
  const int width = textW + 4 * ps_.pad;
  const int height = textH + 2 * ps_.pad;
  const int x = panel_.x + (panel_.width - width) / 2;
  const int y = panel_.y + (panel_.height - height) / 2;
  noticeRect_ = {x, y, width, height};
  const size_t bytes = renderer.getRegionByteSize(x, y, width, height);
  noticeBackdrop_ = bytes ? makeUniqueNoThrow<uint8_t[]>(bytes) : nullptr;
  if (!noticeBackdrop_ || !renderer.copyRegionToBuffer(x, y, width, height, noticeBackdrop_.get(), bytes)) {
    LOG_ERR("JPL", "Cannot keep the page under the notice");
    noticeBackdrop_.reset();
    return;
  }
  renderer.fillRoundedRect(x, y, width, height, ps_.panelRadius, Color::White);
  renderer.drawRoundedRect(x, y, width, height, ps_.border, ps_.panelRadius, true);
  renderer.drawText(UI_12_FONT_ID, x + (width - textW) / 2, y + (height - textH) / 2, message, true);
  if (renderer.supportsAsyncRefresh()) {
    renderer.displayBufferAsync(HalDisplay::FAST_REFRESH);
    noticePending_ = true;
  } else {
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    finishNotice();
  }
}

// The framebuffer stays untouched while a notice refreshes; this ends that.
void JapaneseLookupActivity::finishNotice() {
  if (noticePending_) {
    renderer.waitRefreshComplete();
    renderer.cleanupGrayscaleWithFrameBuffer();
    noticePending_ = false;
  }
  if (noticeBackdrop_) {
    const PanelRect& r = noticeRect_;
    renderer.copyBufferToRegion(r.x, r.y, r.width, r.height, noticeBackdrop_.get(),
                                renderer.getRegionByteSize(r.x, r.y, r.width, r.height));
    noticeBackdrop_.reset();
  }
}

void JapaneseLookupActivity::drawReading(const std::string& reading, const int pitch, const int x, const int y) {
  const int textTop = y + kPitchRoom;
  renderer.drawTextScaled(fontId_, x, textTop, reading.c_str(), kReadingScale, true);
  if (pitch < 0 || !isKanaOnly(reading)) return;
  const auto morae = splitMorae(reading);
  if (morae.empty() || pitch > static_cast<int>(morae.size())) return;
  // A line over the high morae, with a short stroke down where the pitch drops.
  const int lineY = y + 1;
  const int dropH = renderer.getLineHeight(fontId_) * kReadingScale / 256 / 2;
  int cursor = x;
  for (size_t i = 0; i < morae.size(); ++i) {
    const int w = renderer.getTextWidthScaled(fontId_, morae[i].c_str(), kReadingScale);
    if (moraIsHigh(static_cast<int>(i), pitch)) {
      renderer.drawLine(cursor, lineY, cursor + w - 1, lineY, 2, true);
      if (pitch > 0 && static_cast<int>(i) == pitch - 1) {
        renderer.drawLine(cursor + w - 1, lineY, cursor + w - 1, lineY + dropH, 2, true);
      }
    }
    cursor += w;
  }
}

// An outlined bookmark, with a plus while the word can be saved and a check once it is. No solid fill:
// large black areas ghost on e-ink.
void JapaneseLookupActivity::drawSaveButton() {
  renderer.drawRoundedRect(saveRect_.x, saveRect_.y, saveRect_.width, saveRect_.height, saved_ ? 1 : 2,
                           ps_.buttonRadius, true);
  const int x0 = saveRect_.x + (saveRect_.width - kBookmarkW) / 2;
  const int y0 = saveRect_.y + (saveRect_.height - kBookmarkH) / 2;
  const int x1 = x0 + kBookmarkW;
  const int y1 = y0 + kBookmarkH;
  const int midX = x0 + kBookmarkW / 2;
  const int midY = y0 + (kBookmarkH - kBookmarkNotch) / 2;
  renderer.fillRect(x0, y0, kBookmarkW, 2, true);
  renderer.fillRect(x0, y0, 2, kBookmarkH, true);
  renderer.fillRect(x1 - 2, y0, 2, kBookmarkH, true);
  renderer.drawLine(x0, y1 - 1, midX, y1 - kBookmarkNotch - 1, 2, true);
  renderer.drawLine(midX, y1 - kBookmarkNotch - 1, x1 - 1, y1 - 1, 2, true);
  if (saved_) {
    renderer.drawLine(midX - 6, midY, midX - 2, midY + 4, 3, true);
    renderer.drawLine(midX - 2, midY + 4, midX + 5, midY - 4, 3, true);
  } else {
    renderer.fillRect(midX - 5, midY - 1, 10, 2, true);
    renderer.fillRect(midX - 1, midY - 5, 2, 10, true);
  }
}

int JapaneseLookupActivity::drawHeader(const Entry& entry) {
  const int left = panel_.x + ps_.pad;
  int y = panel_.y + ps_.border + ps_.tabH + 8;
  const int lineH = renderer.getLineHeight(fontId_);
  saveRect_ = {};
  if (context_.canSave) {
    saveRect_ = {panel_.x + panel_.width - ps_.pad - ps_.saveW, y - 2, ps_.saveW, ps_.saveH};
    drawSaveButton();
  }
  // The headword's text stops short of the button.
  const int textRight = context_.canSave ? saveRect_.x - 8 : panel_.x + panel_.width - ps_.pad;
  if (!entry.reading.empty() && entry.reading != entry.headword) {
    if (entry.kanji) {
      // On and kun readings, separated by an ideographic space in the converted entry.
      const std::string readings =
          renderer.truncatedText(fontId_, entry.reading.c_str(), (textRight - left) * 256 / kReadingScale);
      renderer.drawTextScaled(fontId_, left, y, readings.c_str(), kReadingScale, true);
    } else {
      drawReading(entry.reading, entry.pitch, left, y);
    }
    y += kPitchRoom + lineH * kReadingScale / 256;
  }
  renderer.drawText(fontId_, left, y, entry.headword.c_str(), true, EpdFontFamily::BOLD);
  if (!entry.surface.empty()) {
    const int hw = renderer.getTextWidth(fontId_, entry.headword.c_str(), EpdFontFamily::BOLD);
    std::string from = "\xE2\x86\x90 ";  // ←
    from += entry.surface;
    const int fromX = left + hw + ps_.pad;
    if (fromX < textRight) {
      from = renderer.truncatedText(fontId_, from.c_str(), (textRight - fromX) * 256 / kSmallScale);
      renderer.drawTextScaled(fontId_, fromX, y + lineH * (256 - kSmallScale) / 256 / 2, from.c_str(), kSmallScale,
                              true);
    }
  }
  y += lineH + 4;
  if (context_.canSave) y = std::max(y, saveRect_.y + saveRect_.height + 4);
  renderer.drawLine(left, y, panel_.x + panel_.width - ps_.pad, y, true);
  return y + 6;
}

void JapaneseLookupActivity::showEntry(const int index, const int screen) {
  if (index < 0 || index >= static_cast<int>(entries_.size())) return;
  entryIndex_ = index;
  screen_ = screen;
  notice_.clear();
  updateSaved();
  requestUpdate();
}

void JapaneseLookupActivity::closeAll() {
  ActivityResult result;
  result.isCancelled = false;
  result.data = OptionSelectionResult{kCloseAll};
  setResult(std::move(result));
  finish();
}

bool JapaneseLookupActivity::lookUpTappedText(const int x, const int y) {
  if (depth_ + 1 >= kMaxDepth) return false;
  for (size_t r = 0; r < runs_.size(); ++r) {
    const TextRun& run = runs_[r];
    if (y < run.y || y >= run.y + run.height || x < run.x || x >= run.x + run.width) continue;
    const std::string& text = lines_[run.line].text;
    // The character under the tap, then the text after it on this and the following lines.
    std::string prefix;
    size_t offset = std::string::npos;
    uint32_t before = 0;
    const auto* p = reinterpret_cast<const unsigned char*>(text.c_str());
    const auto* start = p;
    while (true) {
      const auto* charStart = p;
      const uint32_t cp = utf8NextCodepoint(&p);
      if (!cp) break;
      utf8AppendCodepoint(cp, prefix);
      const int right = run.x + (run.scale == 256 ? renderer.getTextWidth(fontId_, prefix.c_str())
                                                  : renderer.getTextWidthScaled(fontId_, prefix.c_str(), run.scale));
      if (x < right) {
        offset = static_cast<size_t>(charStart - start);
        break;
      }
      before = cp;
    }
    if (offset == std::string::npos) return false;
    std::string scan = text.substr(offset);
    for (size_t next = r + 1; next < runs_.size() && scan.size() < kScanChars * 3; ++next) {
      scan += lines_[runs_[next].line].text;
    }
    if (!startsWithJapanese(scan)) return false;
    // A word found inside an entry is saved with the entry line it was read in.
    auto nested = makeUniqueNoThrow<JapaneseLookupActivity>(
        renderer, mappedInput, std::move(scan), before, fontId_, tapY_, "", depth_ + 1, dictionaryFontFamily_,
        dictionaryFontPointSize_, JapaneseLookupContext{text, context_.bookTitle, context_.canSave});
    if (!nested) {
      LOG_ERR("JPL", "OOM allocating nested lookup");
      return false;
    }
    // The stacked panel takes this one's place, so closing it leaves nothing behind.
    nested->panel_ = panel_;
    nested->inheritedPanel_ = true;
    {
      // The stacked panel keeps layouts of its own; this one's are rebuilt on return.
      RenderLock lock(*this);
      forgetLayouts();
    }
    startActivityForResult(std::move(nested), [this](const ActivityResult& result) {
      const auto* option = std::get_if<OptionSelectionResult>(&result.data);
      if (!result.isCancelled && option && option->index == kCloseAll) {
        closeAll();
        return;
      }
      // The stacked panel restored the reading font when it closed.
      usingDictionaryFont_ = false;
      activateFont();
      forgetLayouts();
      updateSaved();
      requestUpdate();
    });
    return true;
  }
  return false;
}

// The sideways step (+1 next, -1 previous) of a finger that slid across the panel, else 0. The
// system counts a release as a swipe only past 60 px and within 0.7 s, and as a tap below 60 px, so
// a short or slow slide would otherwise look up the word under it or do nothing.
int JapaneseLookupActivity::panelSlideStep() {
  int x = 0, y = 0;
  if (mappedInput.wasScreenTouchDown(x, y)) drag_ = {true, x, y, x, y};
  if (drag_.active && mappedInput.isScreenTouchHeld(x, y)) {
    drag_.lastX = x;
    drag_.lastY = y;
  }
  int startX = 0, startY = 0, endX = 0, endY = 0;
  MappedInputManager::SwipeDir direction = MappedInputManager::SwipeDir::None;
  if (!mappedInput.wasSwipeWithPoints(direction, startX, startY, endX, endY)) {
    if (!drag_.active || !mappedInput.wasScreenTouchReleased()) return 0;
    startX = drag_.startX;
    startY = drag_.startY;
    endX = drag_.lastX;
    endY = drag_.lastY;
  }
  drag_.active = false;
  const bool inside =
      startX >= panel_.x && startX < panel_.x + panel_.width && startY >= panel_.y && startY < panel_.y + panel_.height;
  const int dx = endX - startX;
  const int dy = endY - startY;
  if (!inside || std::abs(dx) < kSlideMinPx || std::abs(dx) <= std::abs(dy)) return 0;
  return dx < 0 ? 1 : -1;
}

void JapaneseLookupActivity::loop() {
  // A sideways slide on the panel moves between dictionary tabs, which are small to tap; with a single
  // tab it steps through the entries. Checked before Back and taps: a rightward slide starting in the
  // left quarter of the screen is also the system's back gesture, which stays available outside the panel.
  if (const int step = panelSlideStep(); step != 0) {
    mappedInput.suppressNextBackRelease();
    if (tabs_.size() > 1) {
      showTab(tabOf(entryIndex_) + step);
    } else if (entryIndex_ + step >= 0 && entryIndex_ + step < static_cast<int>(entries_.size())) {
      showEntry(entryIndex_ + step, 0);
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    DictUtils::cancelAndFinish(*this);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    // Holding Confirm saves the word on boards without touch; a press closes the panels.
    if (context_.canSave && mappedInput.getHeldTime() >= kSaveHoldMs) {
      saveWord();
    } else {
      closeAll();
    }
    return;
  }
  const int entryCount = static_cast<int>(entries_.size());
  const int screenCount = static_cast<int>(screenStarts_.size());
  const auto forward = [&]() {
    if (screen_ + 1 < screenCount) {
      showEntry(entryIndex_, screen_ + 1);
    } else if (entryIndex_ + 1 < entryCount) {
      showEntry(entryIndex_ + 1, 0);
    }
  };
  const auto backward = [&]() {
    if (screen_ > 0) {
      showEntry(entryIndex_, screen_ - 1);
    } else if (entryIndex_ > 0) {
      showEntry(entryIndex_ - 1, 0);
    }
  };

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    forward();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    backward();
    return;
  }

  int x = 0, y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    const bool inside = x >= panel_.x && x < panel_.x + panel_.width && y >= panel_.y && y < panel_.y + panel_.height;
    if (!inside || entries_.empty()) {
      closeAll();
      return;
    }
    const auto hits = [x, y](const PanelRect& r) {
      return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
    };
    if (y < panel_.y + ps_.border + ps_.tabH) {
      if (hits(closeRect_)) {
        closeAll();
        return;
      }
      for (size_t t = 0; t < tabRects_.size(); ++t) {
        if (!hits(tabRects_[t])) continue;
        showTab(static_cast<int>(t));
        return;
      }
      // The scroll marks beside the tabs.
      showTab(tabOf(entryIndex_) + (x < panel_.x + panel_.width / 2 ? -1 : 1));
      return;
    }
    if (moreRect_.width > 0 && hits(moreRect_)) {
      forward();
      return;
    }
    // A little slack around the Save button.
    if (context_.canSave && x >= saveRect_.x - 6 && x < saveRect_.x + saveRect_.width + 6 && y >= saveRect_.y &&
        y < saveRect_.y + saveRect_.height + 6) {
      saveWord();
      return;
    }
    if (lookUpTappedText(x, y)) return;
    if (entryCount <= 1 && screenCount <= 1) {
      closeAll();
      return;
    }
    if (x < panel_.x + panel_.width / 2) {
      backward();
    } else {
      forward();
    }
    return;
  }

  if (tabs_.size() > 1) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      showTab(tabOf(entryIndex_) + 1);
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      showTab(tabOf(entryIndex_) - 1);
      return;
    }
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right) ||
      mappedInput.wasReleased(MappedInputManager::Button::Down) ||
      DictUtils::dictionaryPageButtonTriggered(mappedInput, false)) {
    forward();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Left) ||
             mappedInput.wasReleased(MappedInputManager::Button::Up) ||
             DictUtils::dictionaryPageButtonTriggered(mappedInput, true)) {
    backward();
  }
}

void JapaneseLookupActivity::render(RenderLock&&) {
  if (!laidOutPanel_) layoutPanel();
  runs_.clear();
  // A tab not shown lately has to be laid out first, which can take a second.
  if (panelShown_ && !entries_.empty() && !hasLayout(entryIndex_)) {
    renderer.fillRect(panel_.x + ps_.pad, panel_.y + ps_.border, panel_.width - 2 * ps_.pad, ps_.tabH, false);
    renderer.ensureSdCardFontReady(fontId_, chromeText().c_str(), 0x03);
    drawTabs();
    showNotice(tr(STR_JP_LOADING_DICT));
    // Measuring leaves the framebuffer alone, so it runs while the notice refreshes.
    useEntryLayout();
  }
  finishNotice();
  // Drawn once, before the first panel: it stays in the framebuffer while the panel is open.
  if (!panelShown_) markWord();
  panelShown_ = true;
  if (entries_.empty() && ps_.compactEmpty) {
    drawCompactEmpty();
    return;
  }
  renderer.fillRoundedRect(panel_.x, panel_.y, panel_.width, panel_.height, ps_.panelRadius, Color::White);
  renderer.drawRoundedRect(panel_.x, panel_.y, panel_.width, panel_.height, ps_.border, ps_.panelRadius, true);
  const int left = panel_.x + ps_.pad;
  const int lineH = renderer.getLineHeight(fontId_);

  if (entries_.empty()) {
    const char* message = DictIndex::isAvailable() ? tr(STR_JP_NO_ENTRY) : tr(STR_JP_DICT_NOT_INSTALLED);
    std::string shown;
    const auto* p = reinterpret_cast<const unsigned char*>(scanText_.c_str());
    for (int n = 0; n < 6; ++n) {
      const uint32_t cp = utf8NextCodepoint(&p);
      if (!cp) break;
      utf8AppendCodepoint(cp, shown);
    }
    renderer.ensureSdCardFontReady(fontId_, shown.c_str(), 0x03);
    renderer.drawText(fontId_, left, panel_.y + ps_.pad, shown.c_str(), true, EpdFontFamily::BOLD);
    renderer.drawText(UI_12_FONT_ID, left, panel_.y + ps_.pad + lineH + ps_.pad, message, true);
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  const Entry& entry = entries_[static_cast<size_t>(entryIndex_)];
  renderer.ensureSdCardFontReady(fontId_, chromeText().c_str(), 0x03);
  bodyTop_ = drawHeader(entry);
  bodyBottom_ = panel_.y + panel_.height - ps_.footerH;
  useEntryLayout();
  splitScreens();
  screen_ = std::clamp(screen_, 0, static_cast<int>(screenStarts_.size()) - 1);

  // Body: this screen's lines.
  const size_t first = screenStarts_[static_cast<size_t>(screen_)];
  const size_t last =
      static_cast<size_t>(screen_) + 1 < screenStarts_.size() ? screenStarts_[screen_ + 1] : lines_.size();
  int y = bodyTop_;
  for (size_t i = first; i < last; ++i) {
    const Line& line = lines_[i];
    const int x = left + line.indent;
    switch (line.kind) {
      case Line::Kind::Text:
        if (!line.label.empty()) renderer.drawText(fontId_, left, y, line.label.c_str(), true, EpdFontFamily::BOLD);
        renderer.drawText(fontId_, x, y, line.text.c_str(), true);
        runs_.push_back({x, y, renderer.getTextWidth(fontId_, line.text.c_str()), line.height, 256, i});
        break;
      case Line::Kind::Small:
        renderer.drawTextScaled(fontId_, x, y, line.text.c_str(), kSmallScale, true);
        runs_.push_back(
            {x, y, renderer.getTextWidthScaled(fontId_, line.text.c_str(), kSmallScale), line.height, kSmallScale, i});
        break;
      case Line::Kind::SenseHead: {
        int cx = x;
        if (!line.text.empty()) {
          renderer.drawText(fontId_, cx, y + (line.height - lineH) / 2, line.text.c_str(), true, EpdFontFamily::BOLD);
          cx += renderer.getTextWidth(fontId_, "00.", EpdFontFamily::BOLD);
        }
        // Tag chips: small labels in rounded boxes, as Yomitan draws part-of-speech tags.
        for (const auto& chip : line.chips) {
          const int tw = renderer.getTextWidthScaled(fontId_, chip.c_str(), kChipScale);
          const int cw = tw + 10;
          if (cx + cw > panel_.x + panel_.width - ps_.pad) break;
          renderer.drawRoundedRect(cx, y + 1, cw, line.height - 2, 1, ps_.chipRadius, true);
          renderer.drawTextScaled(fontId_, cx + 5, y + 3, chip.c_str(), kChipScale, true);
          cx += cw + 4;
        }
        break;
      }
      case Line::Kind::Heading:
        renderer.drawText(fontId_, x, y, line.text.c_str(), true, EpdFontFamily::BOLD);
        runs_.push_back({x, y, renderer.getTextWidth(fontId_, line.text.c_str(), EpdFontFamily::BOLD), line.height,
                         256, i});
        break;
      case Line::Kind::Gap:
        break;
    }
    y += line.height;
  }

  // The tabs' glyphs may have been replaced while the body loaded.
  renderer.ensureSdCardFontReady(fontId_, chromeText().c_str(), 0x03);
  drawTabs();
  drawFooter();
  if (ps_.noticeCard && !notice_.empty()) drawNoticeCard();
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
