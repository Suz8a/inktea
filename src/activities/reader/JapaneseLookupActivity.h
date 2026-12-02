#pragma once

#include <WordLookup.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "../Activity.h"
#include "components/UITheme.h"

// Where one character of the page text is drawn.
struct JapaneseCharMark {
  int16_t x = 0;
  int16_t y = 0;
  int16_t width = 0;
  int16_t height = 0;
};

// What the reader knows about the looked-up word, for saving it as a study word and marking it.
struct JapaneseLookupContext {
  std::string sentence;
  std::string bookTitle;
  bool canSave = false;
  // One per character of the scan text, as far as it runs on the tapped page.
  std::vector<JapaneseCharMark> marks;
};

// Japanese word lookup in a panel over the page, in the manner of Yomitan-style readers (Hoshi):
// the reading with its pitch accent, the headword, tag chips, numbered senses with examples, and
// one page per entry, grouped in a tab per dictionary (then one for the kanji). A tap on
// Japanese text inside an entry looks that word up in a panel stacked on this one.
//
// Dictionaries are Matcha Reader's Yomitan conversions in /dictionaries/jp/. The reader's
// framebuffer still holds the page when this opens, so only the panel is drawn over it.
class JapaneseLookupActivity final : public Activity {
 public:
  // scanText: the text starting at the tapped character (a few dozen characters).
  // precedingCp: the character before it, 0 if none. bookReading: furigana the book gives the
  // tapped word. tapY decides which half of the screen the panel takes. depth: stacking level.
  // dictionaryFontFamily / dictionaryFontPointSize: the Dictionary Font settings in effect for the
  // book ("" and 0 follow the reading font); fontId is the reading font, used when they are unset.
  JapaneseLookupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string scanText,
                         uint32_t precedingCp, int fontId, int tapY, std::string bookReading = "", int depth = 0,
                         std::string dictionaryFontFamily = "", uint8_t dictionaryFontPointSize = 0,
                         JapaneseLookupContext context = {});

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool usesMenuButtonOrientation() const override { return false; }

  // True when the text starts with a character the Japanese dictionary can match.
  static bool startsWithJapanese(const std::string& text);

  struct Sense {
    std::vector<std::string> tags;
    std::vector<std::string> glosses;
    std::vector<std::string> notes;  // examples (Japanese line, then its translation) and remarks
  };

  struct Entry {
    std::string headword;
    std::string reading;
    int pitch = -1;  // downstep mora (0 = heiban), -1 when unknown
    std::string source;
    std::string surface;      // the page text when it differs from the headword (a conjugated form)
    std::string bookReading;  // the book's furigana, when the dictionary reads it differently
    bool kanji = false;
    bool grammar = false;     // a grammar-dictionary entry: sections instead of numbered senses
    std::string subtitle;     // a grammar entry's own heading (ている〈進行・継続〉)
    std::vector<Sense> senses;
  };

  // A line of the laid-out entry body.
  struct Line {
    enum class Kind : uint8_t { Text, Small, SenseHead, Gap, Heading };
    Kind kind = Kind::Text;
    int indent = 0;
    int height = 0;
    std::string text;               // Text / Small / the sense number for SenseHead
    std::string label;              // a sense number drawn before a Text line, left of its indent
    std::vector<std::string> chips;  // SenseHead tags
  };

 private:
  // Panel geometry from the active theme (read once per panel).
  const LookupPanelStyle ps_ = GUI.lookupPanelStyle();
  struct PanelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
  };
  // Where a drawn text run sits, so a tap inside the entry can be resolved to a character.
  struct TextRun {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    uint16_t scale = 256;
    size_t line = 0;
  };

  // The entries of one dictionary (or all the kanji), shown behind one tab.
  struct Tab {
    std::string label;
    int first = 0;
    int count = 0;
  };

  // The finger now on the screen, followed to recognise slides the system does not report.
  struct Drag {
    bool active = false;
    int startX = 0;
    int startY = 0;
    int lastX = 0;
    int lastY = 0;
  };
  Drag drag_{};
  bool noticePending_ = false;  // a notice is still refreshing; finish before drawing again
  bool panelShown_ = false;
  // The page under a notice, put back once the notice is on screen: the panel may not cover it.
  std::unique_ptr<uint8_t[]> noticeBackdrop_;
  PanelRect noticeRect_{};

  JapaneseLookupContext context_;
  std::vector<Tab> tabs_;
  std::vector<PanelRect> tabRects_;  // by tab; empty width when scrolled out of the strip
  PanelRect closeRect_{};
  PanelRect saveRect_{};
  PanelRect moreRect_{};  // the footer's "More" label, when the theme draws one
  int firstTab_ = 0;
  std::string matchedText_;  // the looked-up word as written on the page
  bool saved_ = false;       // the current entry is already a study word
  std::string notice_;

  std::string scanText_;
  uint32_t precedingCp_;
  int fontId_;
  int tapY_;
  std::string bookReading_;
  int depth_;
  std::string dictionaryFontFamily_;
  uint8_t dictionaryFontPointSize_;
  bool usingDictionaryFont_ = false;
  bool attachedFallback_ = false;

  std::vector<Entry> entries_;
  std::vector<uint32_t> seenHashes_;  // entries already shown, by their text
  int entryIndex_ = 0;
  int screen_ = 0;
  std::vector<Line> lines_;          // the current entry, laid out
  std::vector<size_t> screenStarts_;  // first line of each screen of the current entry
  std::vector<TextRun> runs_;         // text drawn on the current screen
  PanelRect panel_{};
  int bodyTop_ = 0;
  int bodyBottom_ = 0;
  bool laidOutPanel_ = false;
  bool inheritedPanel_ = false;  // placed by the panel underneath
  int laidOutEntry_ = -1;
  // Layouts of entries shown before, so going back to a tab does not break its lines again. Capped
  // by count and by total lines (their text sits in internal RAM), and dropped when the panel closes
  // or stacks another on top.
  struct Layout {
    int entry = -1;
    std::vector<Line> lines;
  };
  static constexpr size_t kKeptLayouts = 3;
  static constexpr size_t kKeptLines = 160;
  std::array<Layout, kKeptLayouts> keptLayouts_;
  size_t nextLayoutSlot_ = 0;

  void activateFont();
  void lookUp();
  void addEntriesFrom(const std::string& definition, const std::string& headword, const std::string& source,
                      bool grammar = false);
  void layoutPanel();
  void layoutEntry();
  void useEntryLayout();
  void splitScreens();
  void forgetLayouts();
  bool hasLayout(int entry) const;
  void markWord();
  size_t matchedMarks() const;
  void fitPanelAroundWord();
  void showNotice(const char* message);
  void finishNotice();
  void wrapText(const std::string& text, int width, uint16_t scale, Line::Kind kind, int indent);
  int drawHeader(const Entry& entry);
  void drawSaveButton();
  void drawReading(const std::string& reading, int pitch, int x, int y);
  void showEntry(int index, int screen);
  bool lookUpTappedText(int x, int y);
  void buildTabs();
  int tabOf(int entry) const;
  void showTab(int tab);
  void drawTabs();
  void drawFooter();
  void drawNoticeCard();
  void drawCompactEmpty();
  std::string chromeText() const;
  void updateSaved();
  void saveWord();
  void closeAll();
  int panelSlideStep();
};
