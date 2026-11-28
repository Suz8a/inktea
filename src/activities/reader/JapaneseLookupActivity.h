#pragma once

#include <WordLookup.h>

#include <string>
#include <vector>

#include "../Activity.h"

// Japanese word lookup in a panel over the page, using Matcha Reader's Yomitan-converted
// dictionaries (/dictionaries/jp/vocab.*, names.*, grammar.*). The lookup reads the longest
// dictionary word starting at the tapped character and undoes conjugations (読んで → 読む).
//
// The reader's framebuffer still holds the page when this opens, so only the panel is drawn
// over it; the reader redraws the full page when the panel closes.
class JapaneseLookupActivity final : public Activity {
 public:
  // scanText: the page text starting at the tapped character (a few dozen characters).
  // precedingCp: the character before it, 0 if none. bookReading: furigana the book gives the
  // tapped word, shown above the dictionary's readings. tapY decides the panel's half.
  JapaneseLookupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string scanText,
                         uint32_t precedingCp, int fontId, int tapY, std::string bookReading = "");

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool usesMenuButtonOrientation() const override { return false; }

  // True when the tapped text starts with a character the Japanese dictionary can match.
  static bool startsWithJapanese(const std::string& text);

 private:
  struct PanelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
  };

  std::string scanText_;
  uint32_t precedingCp_;
  int fontId_;
  int tapY_;
  std::string bookReading_;

  bool found_ = false;
  std::string headword_;
  std::string matchedText_;  // the text on the page the entry covers
  std::vector<std::string> lines_;
  int linesPerPage_ = 1;
  int page_ = 0;
  int pageCount_ = 1;
  PanelRect panel_{};
  bool laidOut_ = false;

  void layoutPanel();
  void wrapInto(const std::string& text, int maxWidth);
  void changePage(int delta);
};
