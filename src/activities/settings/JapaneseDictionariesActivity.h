#pragma once

#include "../Activity.h"
#include "util/JapaneseDictionaryConfig.h"

// Settings > Reader > Japanese Dictionaries: turn each installed Japanese dictionary on or off and
// set the order the lookup panel shows them in, as Yomitan-style readers do.
//
// Touch: tap a row to turn it on or off, tap ▲ / ▼ to move it. Buttons: Up/Down select a row,
// Confirm turns it on or off, Left/Right move it up or down. Back saves and returns.
class JapaneseDictionariesActivity final : public Activity {
 public:
  JapaneseDictionariesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("JapaneseDictionaries", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  JapaneseDictionaryConfig config_;
  int selected_ = 0;
  bool dirty_ = false;
  int listTop_ = 0;
  int rowHeight_ = 0;
  int arrowsLeft_ = 0;  // x where the ▲ ▼ buttons start
  int arrowWidth_ = 0;

  void toggle(int index);
  void move(int index, int delta);
  void close();
  void renderInktea(const std::vector<JapaneseDictionaryConfig::Item>& items);
};
