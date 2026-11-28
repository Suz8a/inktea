#include "VerticalChapter.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <Utf8.h>
#include <expat.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "../Epub.h"
#include "RubySize.h"
#include "htmlEntities.h"

namespace {

using RubyRun = VerticalParsedText::RubyRun;

// Characters handed to the layout per call. A larger batch only costs PSRAM on this board; the
// boundary falls between calls, so a paragraph split here continues in the same column.
constexpr size_t kChunkChars = 600;
constexpr size_t kBatchChars = 640;

bool tagIs(const char* name, const char* tag) { return strcmp(name, tag) == 0; }

bool isSkipTag(const char* name) {
  return tagIs(name, "head") || tagIs(name, "style") || tagIs(name, "script") || tagIs(name, "title") ||
         tagIs(name, "svg") || tagIs(name, "math");
}

bool isBlockTag(const char* name) {
  static const char* const kBlocks[] = {"p",    "div",     "h1",      "h2",      "h3",         "h4",      "h5",
                                        "h6",   "li",      "ul",      "ol",      "blockquote", "section", "article",
                                        "body", "tr",      "td",      "th",      "dt",         "dd",      "dl",
                                        "pre",  "figure",  "header",  "footer",  "aside",      "nav",     "table",
                                        "hr",   "caption", "address", "details", "summary",    "main"};
  for (const char* tag : kBlocks) {
    if (strcmp(name, tag) == 0) return true;
  }
  return false;
}

// Characters vertical text draws as others. The two- and three-em dashes (⸺ ⸻) many Japanese
// e-books use for ―― are missing from most Japanese fonts and absent from the rotation table, so
// they are set as two or three bars (―), which rotate. The half-width prolonged sound mark (ｰ),
// which some books use for ―― in headings, is set as its full-width form (ー), which rotates.
void substituteVerticalForms(std::string& text) {
  struct Substitution {
    const char* from;  // UTF-8, 3 bytes
    const char* to;
  };
  static constexpr Substitution kSubstitutions[] = {
      {"\xE2\xB8\xBA", "\xE2\x80\x95\xE2\x80\x95"},              // ⸺ -> ――
      {"\xE2\xB8\xBB", "\xE2\x80\x95\xE2\x80\x95\xE2\x80\x95"},  // ⸻ -> ―――
      {"\xEF\xBD\xB0", "\xE3\x83\xBC"},                          // ｰ -> ー
  };
  if (text.find("\xE2\xB8") == std::string::npos && text.find("\xEF\xBD\xB0") == std::string::npos) return;
  std::string out;
  out.reserve(text.size() + 6);
  for (size_t i = 0; i < text.size();) {
    bool replaced = false;
    for (const auto& sub : kSubstitutions) {
      if (text.compare(i, 3, sub.from) == 0) {
        out += sub.to;
        i += 3;
        replaced = true;
        break;
      }
    }
    if (!replaced) out.push_back(text[i++]);
  }
  text.swap(out);
}

bool isBoldTag(const char* name) {
  return tagIs(name, "b") || tagIs(name, "strong") || (name[0] == 'h' && name[1] >= '1' && name[1] <= '6' && !name[2]);
}

// Drops tag-indentation whitespace. Source newlines carry no meaning in Japanese text, and an
// ASCII space next to a CJK character is almost always markup formatting.
std::string normalizeWhitespace(const std::string& in) {
  std::string out;
  out.reserve(in.size());
  for (size_t i = 0; i < in.size(); ++i) {
    char c = in[i];
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (c == ' ') {
      if (out.empty() || out.back() == ' ') continue;
      // Look ahead to the next non-space byte.
      size_t j = i + 1;
      while (j < in.size() && (in[j] == ' ' || in[j] == '\n' || in[j] == '\r' || in[j] == '\t')) ++j;
      const unsigned char prev = static_cast<unsigned char>(out.back());
      const unsigned char next = j < in.size() ? static_cast<unsigned char>(in[j]) : 0;
      if (prev >= 0x80 || next >= 0x80 || next == 0) continue;
    }
    out.push_back(c);
  }
  return out;
}

struct ChapterBuilder {
  VerticalParsedText& layout;
  GfxRenderer& renderer;
  int fontId;
  std::vector<VerticalPage>& pages;
  XML_Parser parser = nullptr;

  int skipDepth = 0;
  int rpDepth = 0;
  int boldDepth = 0;
  bool inRuby = false;
  bool inRt = false;
  std::string plain;       // current unannotated text
  uint8_t plainStyle = 0;  // style of `plain`
  std::string rubyBase;
  std::string rtText;
  std::vector<RubyRun> runs;
  uint32_t visibleOffset = 0;
  uint32_t paragraphs = 0;

  ChapterBuilder(VerticalParsedText& layout, GfxRenderer& renderer, const int fontId, std::vector<VerticalPage>& pages)
      : layout(layout), renderer(renderer), fontId(fontId), pages(pages) {}

  uint8_t currentStyle() const { return boldDepth > 0 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR; }

  static void onPageReady(void* ctx, const VerticalPage& page) {
    static_cast<ChapterBuilder*>(ctx)->pages.push_back(page);
  }

  void flushLayout(const bool finalFlush) {
    if (!finalFlush && layout.pendingCount() == 0) return;
    auto done = layout.layoutPages(this, &onPageReady, finalFlush);
    layout.reset();
    for (auto& p : done) pages.push_back(std::move(p));
  }

  void pushRun(std::string base, std::string ruby) {
    base = normalizeWhitespace(base);
    substituteVerticalForms(base);
    if (base.empty()) return;
    RubyRun run;
    run.rubyText = normalizeWhitespace(ruby);
    run.style = currentStyle();
    run.visibleTextOffset = visibleOffset;
    visibleOffset += static_cast<uint32_t>(utf8Count(base));
    run.baseText = std::move(base);
    runs.push_back(std::move(run));
  }

  static size_t utf8Count(const std::string& s) {
    size_t n = 0;
    for (const char c : s) {
      if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++n;
    }
    return n;
  }

  void flushPlain() {
    if (plain.empty()) return;
    std::string text;
    text.swap(plain);
    RubyRun run;
    text = normalizeWhitespace(text);
    substituteVerticalForms(text);
    if (text.empty()) return;
    run.style = plainStyle;
    run.visibleTextOffset = visibleOffset;
    visibleOffset += static_cast<uint32_t>(utf8Count(text));
    run.baseText = std::move(text);
    runs.push_back(std::move(run));
  }

  void appendPlain(const char* s, const int len) {
    const uint8_t style = currentStyle();
    if (!plain.empty() && style != plainStyle) flushPlain();
    if (plain.empty()) plainStyle = style;
    plain.append(s, static_cast<size_t>(len));
  }

  // Splits long unannotated runs so no layout call sees more than kChunkChars characters.
  void emitParagraph() {
    flushPlain();
    if (inRuby && !rubyBase.empty()) {
      pushRun(rubyBase, "");
      rubyBase.clear();
    }
    // Strip a leading ASCII space left by markup.
    while (!runs.empty() && runs.front().baseText.empty()) runs.erase(runs.begin());
    if (runs.empty()) return;

    for (const auto& run : runs) {
      renderer.ensureSdCardFontReady(fontId, run.baseText.c_str(), 0x03);
      if (!run.rubyText.empty()) renderer.ensureSdCardFontReady(fontId, run.rubyText.c_str(), 0x01);
    }

    std::vector<RubyRun> chunk;
    size_t chunkChars = 0;
    bool continues = false;
    const auto sendChunk = [&]() {
      if (chunk.empty()) return;
      layout.addAnnotatedParagraph(chunk, continues);
      continues = true;
      chunk.clear();
      chunkChars = 0;
      if (layout.pendingCount() >= kBatchChars) flushLayout(false);
    };

    for (auto& run : runs) {
      if (run.rubyText.empty()) {
        // Split a long plain run on codepoint boundaries.
        size_t start = 0;
        while (start < run.baseText.size()) {
          size_t end = start;
          size_t count = 0;
          const size_t room = kChunkChars > chunkChars ? kChunkChars - chunkChars : 0;
          while (end < run.baseText.size() && count < std::max<size_t>(room, 1)) {
            ++end;
            while (end < run.baseText.size() && (static_cast<unsigned char>(run.baseText[end]) & 0xC0) == 0x80) ++end;
            ++count;
          }
          RubyRun piece = run;
          piece.baseText = run.baseText.substr(start, end - start);
          piece.visibleTextOffset = run.visibleTextOffset + static_cast<uint32_t>(utf8Count(run.baseText.substr(0, start)));
          chunk.push_back(std::move(piece));
          chunkChars += count;
          start = end;
          if (chunkChars >= kChunkChars) sendChunk();
        }
      } else {
        chunkChars += utf8Count(run.baseText);
        chunk.push_back(std::move(run));
        if (chunkChars >= kChunkChars) sendChunk();
      }
    }
    sendChunk();
    runs.clear();

    // Let lower-priority tasks run during a long build.
    if (++paragraphs % 64 == 0) vTaskDelay(1);
  }

  static void XMLCALL startElement(void* userData, const XML_Char* name, const XML_Char** /*atts*/) {
    auto* self = static_cast<ChapterBuilder*>(userData);
    if (self->skipDepth > 0) {
      ++self->skipDepth;
      return;
    }
    if (isSkipTag(name)) {
      self->skipDepth = 1;
      return;
    }
    if (tagIs(name, "rp")) {
      ++self->rpDepth;
      return;
    }
    if (tagIs(name, "br")) {
      self->emitParagraph();
      return;
    }
    if (isBlockTag(name)) {
      self->emitParagraph();
    }
    if (isBoldTag(name)) {
      self->flushPlain();
      ++self->boldDepth;
    }
    if (tagIs(name, "ruby")) {
      self->flushPlain();
      self->inRuby = true;
      self->rubyBase.clear();
    } else if (tagIs(name, "rt") && self->inRuby) {
      self->inRt = true;
      self->rtText.clear();
    }
  }

  static void XMLCALL endElement(void* userData, const XML_Char* name) {
    auto* self = static_cast<ChapterBuilder*>(userData);
    if (self->skipDepth > 0) {
      --self->skipDepth;
      return;
    }
    if (tagIs(name, "rp")) {
      if (self->rpDepth > 0) --self->rpDepth;
      return;
    }
    if (tagIs(name, "rt") && self->inRt) {
      self->inRt = false;
      if (!self->rubyBase.empty()) {
        self->pushRun(self->rubyBase, self->rtText);
        self->rubyBase.clear();
      } else if (!self->runs.empty() && !self->runs.back().rubyText.empty()) {
        // A second <rt> for the same base (<ruby>漢字<rt>かん</rt><rt>じ</rt></ruby>).
        self->runs.back().rubyText += normalizeWhitespace(self->rtText);
      }
      self->rtText.clear();
      return;
    }
    if (tagIs(name, "ruby") && self->inRuby) {
      if (!self->rubyBase.empty()) self->pushRun(self->rubyBase, "");
      self->rubyBase.clear();
      self->inRuby = false;
      return;
    }
    if (isBoldTag(name)) {
      self->flushPlain();
      if (self->boldDepth > 0) --self->boldDepth;
    }
    if (isBlockTag(name)) self->emitParagraph();
  }

  void text(const char* s, const int len) {
    if (skipDepth > 0 || rpDepth > 0 || len <= 0) return;
    if (inRt) {
      rtText.append(s, static_cast<size_t>(len));
    } else if (inRuby) {
      rubyBase.append(s, static_cast<size_t>(len));
    } else {
      appendPlain(s, len);
    }
  }

  static void XMLCALL characterData(void* userData, const XML_Char* s, const int len) {
    static_cast<ChapterBuilder*>(userData)->text(s, len);
  }

  static void XMLCALL defaultHandler(void* userData, const XML_Char* s, const int len) {
    if (len >= 3 && s[0] == '&' && s[len - 1] == ';') {
      if (const char* value = lookupHtmlEntity(s, static_cast<size_t>(len))) {
        static_cast<ChapterBuilder*>(userData)->text(value, static_cast<int>(strlen(value)));
      }
    }
  }
};

}  // namespace

bool VerticalChapter::build(const std::shared_ptr<Epub>& epub, const int spineIndex, GfxRenderer& renderer,
                            const Options& options) {
  pages_.clear();
  pages_.shrink_to_fit();
  spineIndex_ = spineIndex;
  truncated_ = false;
  metricsUnavailable_ = false;
  currentPage = 0;
  if (!epub || spineIndex < 0 || spineIndex >= epub->getSpineItemsCount()) return false;

  // The em (漢's advance) sets every cell. A font whose metrics are not available yet measures it
  // as 0, and the layout would then use the line height: cells about 1.45 em, text spread apart.
  bool measured = false;
  int emPx = verticalCellPx(renderer, options.fontId, &measured);
  if (!measured) {
    vTaskDelay(1);
    emPx = verticalCellPx(renderer, options.fontId, &measured);
  }
#ifdef SIMULATOR
  // Test hook: CROSSINK_SIM_FAIL_EM=n refuses the first n measurements, as a cold font would.
  static int simFailures = getenv("CROSSINK_SIM_FAIL_EM") ? atoi(getenv("CROSSINK_SIM_FAIL_EM")) : 0;
  if (simFailures > 0) {
    --simFailures;
    measured = false;
  }
#endif
  if (!measured && !options.allowUnmeasuredFont) {
    LOG_ERR("VCH", "Font %d cannot measure its em yet; chapter %d not laid out", options.fontId, spineIndex);
    metricsUnavailable_ = true;
    return false;
  }

  const auto spine = epub->getSpineItem(spineIndex);
  size_t size = 0;
  // The whole chapter document, read once; malloc places a block this size in PSRAM.
  uint8_t* bytes = epub->readItemContentsToBytes(spine.href, &size, true);
  if (!bytes) {
    LOG_ERR("VCH", "Could not read chapter %d (%s)", spineIndex, spine.href.c_str());
    return false;
  }
  const unsigned long startMs = millis();

  VerticalParsedText layout(renderer, options.fontId, options.viewportWidth, options.viewportHeight);
  layout.preallocateStream();

  // Column gap (行間) in quarter ems, as Matcha sets it: ruby is drawn in the gap beside its
  // column, so the gap is wider while furigana are shown.
  renderer.ensureSdCardFontReady(options.fontId, "\xe6\xbc\xa2\xe3\x81\x82", 0x01);  // 漢あ
  emPx = std::max(1, emPx);
  static constexpr int kGapWithRuby[] = {2, 3, 4};
  static constexpr int kGapPlain[] = {1, 2, 3};
  const int level = std::clamp<int>(options.lineSpacing, 0, 2);
  const int gapQuarterEms = options.furiganaShown ? kGapWithRuby[level] : kGapPlain[level];
  layout.setColumnGapPx(ruby::verticalColumnGapPx(emPx, gapQuarterEms, options.furiganaShown, options.rubyScale));
  layout.setRubyShown(options.furiganaShown);
  layout.setRubyScale(options.rubyScale);
  if (options.furiganaShown) {
    int insetTop = 0, insetRight = 0, insetBottom = 0, insetLeft = 0;
    renderer.getOrientedViewableTRBL(&insetTop, &insetRight, &insetBottom, &insetLeft);
    const int visibleMarginPx = std::max(0, static_cast<int>(options.rightMarginPx) - insetRight);
    int rubyReachPx = ruby::partUp(emPx, options.rubyScale);
    GlyphInk ink;
    if (measureGlyphInk(renderer, options.fontId, 0x3042, 0, &ink) && ink.width > 0) {  // あ
      rubyReachPx = ruby::partUp(ink.left + ink.width, options.rubyScale);
    }
    layout.setRightPaddingPx(std::max(0, rubyReachPx - visibleMarginPx));
  }
  renderer.setRubyScale(options.rubyScale);

  ChapterBuilder builder(layout, renderer, options.fontId, pages_);
  XML_Parser parser = XML_ParserCreate("UTF-8");
  if (!parser) {
    LOG_ERR("VCH", "Could not allocate XML parser");
    free(bytes);
    return false;
  }
  builder.parser = parser;
  XML_SetUserData(parser, &builder);
  XML_SetElementHandler(parser, &ChapterBuilder::startElement, &ChapterBuilder::endElement);
  XML_SetCharacterDataHandler(parser, &ChapterBuilder::characterData);
  XML_SetDefaultHandlerExpand(parser, &ChapterBuilder::defaultHandler);
  if (XML_Parse(parser, reinterpret_cast<const char*>(bytes), static_cast<int>(size), XML_TRUE) == XML_STATUS_ERROR) {
    // Keep what was parsed: an unknown entity late in a chapter should not lose the chapter.
    LOG_ERR("VCH", "XML error in chapter %d at line %lu: %s", spineIndex,
            static_cast<unsigned long>(XML_GetCurrentLineNumber(parser)), XML_ErrorString(XML_GetErrorCode(parser)));
  }
  XML_ParserFree(parser);
  free(bytes);

  builder.emitParagraph();
  builder.flushLayout(true);
  truncated_ = layout.everDroppedForHeap();
  LOG_INF("VCH", "Chapter %d: %d vertical pages in %lu ms%s", spineIndex, pageCount(), millis() - startMs,
          truncated_ ? " (truncated on low memory)" : "");
  return true;
}
