#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../Activity.h"
#include "util/ButtonNavigator.h"
#include "util/JapaneseStudyWords.h"

// The saved Japanese study words, newest first: a list, one word's detail with its sentence, and
// the Anki export.
class JapaneseStudyWordsActivity final : public Activity {
 public:
  JapaneseStudyWordsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("JapaneseStudyWords", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Box {
    int x = 0, y = 0, width = 0, height = 0;
    bool contains(const int px, const int py) const { return px >= x && px < x + width && py >= y && py < y + height; }
  };

  std::vector<uint32_t> offsets_;           // newest first
  std::vector<JapaneseStudyWord> visible_;  // the words of the page on screen
  int selected_ = 0;                        // offsets_.size() selects the export button
  int top_ = 0;
  int rows_ = 1;
  bool detail_ = false;
  std::string status_;
  Box listBox_{};
  Box button_{};
  ButtonNavigator navigator_;

  void reload();
  void loadVisible();
  void select(int index);
  void openDetail(int index);
  void exportWords();
  void confirmRemove();
  int drawWrapped(int fontId, const std::string& text, int x, int y, int width, int maxLines) const;
};
