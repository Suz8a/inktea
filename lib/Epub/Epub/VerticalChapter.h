#pragma once

#include <memory>
#include <string>
#include <vector>

#include "VerticalParsedText.h"

class Epub;
class GfxRenderer;

// One chapter laid out in vertical (tategaki) columns, right to left.
//
// The column layout engine (VerticalParsedText) and the page renderer (VerticalTextBlock) come
// from Matcha Reader. This loader is CrossInk's own, written for boards with PSRAM: it parses the
// chapter XHTML once (paragraphs, bold, and <ruby>/<rt> furigana) and keeps the laid-out pages in
// memory while the chapter is open, instead of Matcha's incremental SD page cache. A page is
// about 20 bytes per character, so a 30k-character chapter holds roughly 600 KB; vectors this
// size are placed in PSRAM by the allocator.
class VerticalChapter {
 public:
  struct Options {
    int fontId = 0;
    uint16_t viewportWidth = 0;
    uint16_t viewportHeight = 0;
    bool furiganaShown = true;
    uint16_t rubyScale = 128;   // 8.8, relative to the base text
    uint8_t lineSpacing = 1;    // 0 tight, 1 normal, 2 wide (column gap)
    uint16_t rightMarginPx = 0;  // screen margin right of the text area
    // Build even when the font cannot measure its em (cells then use the line height, which is
    // larger). Only for a last attempt: see metricsUnavailable().
    bool allowUnmeasuredFont = false;
  };

  // Parses and lays out spine item `spineIndex`. False when the chapter could not be read; a
  // chapter with no text succeeds with zero pages.
  bool build(const std::shared_ptr<Epub>& epub, int spineIndex, GfxRenderer& renderer, const Options& options);

  int pageCount() const { return static_cast<int>(pages_.size()); }
  const VerticalPage* page(int index) const {
    return index >= 0 && index < pageCount() ? &pages_[static_cast<size_t>(index)] : nullptr;
  }
  int spineIndex() const { return spineIndex_; }
  // A glyph's range in the chapter's source text, in the coordinates clippings are saved in.
  static uint32_t sourceStart(const VerticalGlyph& g) { return g.byteOffset >> 2; }
  static uint32_t sourceEnd(const VerticalPage& page, const VerticalGlyph& g);
  // The page holding a source position, or the last page.
  int pageForSourceOffset(uint32_t offset) const;
  // True when the layout dropped text on low memory; the pages are usable but incomplete.
  bool truncated() const { return truncated_; }
  // True when the last build() was refused because the font could not measure its em (a reading
  // font just reloaded, its metrics not yet available). Laying out then would set every cell at the
  // line height, too wide; the caller retries instead.
  bool metricsUnavailable() const { return metricsUnavailable_; }

  int currentPage = 0;

 private:
  std::vector<VerticalPage> pages_;
  int spineIndex_ = -1;
  bool truncated_ = false;
  bool metricsUnavailable_ = false;
};
