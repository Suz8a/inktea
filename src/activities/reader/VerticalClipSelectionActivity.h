#pragma once

#include <cstdint>
#include <string>

#include "../Activity.h"

class VerticalChapter;
struct VerticalPage;

// Selects a passage on vertical pages to highlight. A tap moves the nearer end of the selection,
// swipes turn pages (as vertical reading does), and a toolbar saves, looks up or cancels. With
// buttons: Up/Down move the end by a character, Left/Right by a column, Confirm fixes the start
// and then saves.
class VerticalClipSelectionActivity final : public Activity {
 public:
  // anchorGlyph: the long-pressed glyph on `page`, or -1 to choose the start here.
  VerticalClipSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const VerticalChapter& chapter,
                                uint16_t spineIndex, int fontId, int originX, int originY, int page, int anchorGlyph);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int MAX_PAGES = 3;
  struct Position {
    int page = 0;
    int glyph = 0;
    bool operator<(const Position& other) const { return page != other.page ? page < other.page : glyph < other.glyph; }
  };

  const VerticalChapter& chapter_;
  uint16_t spineIndex_;
  int fontId_;
  int originX_;
  int originY_;
  int viewPage_;
  Position start_{};
  Position end_{};
  bool hasSelection_ = false;
  bool startFixed_ = false;
  bool toolbarOnTop_ = false;
  std::string notice_;

  int ordinal(const Position& position) const;
  bool step(Position& position, int delta) const;
  std::string selectedText() const;
  bool setRange(Position start, Position end);
  void extendTo(const Position& target);
  void moveEnd(int characters, int columns);
  void finishWith(bool lookUp);
  void cancel();
  void drawSelection(const VerticalPage& page) const;
  void toolbarRect(int& x, int& y, int& width, int& height) const;
};
