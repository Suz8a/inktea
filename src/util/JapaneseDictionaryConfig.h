#pragma once

#include <string>
#include <vector>

// Which Japanese dictionaries the lookup panel shows, and in what order, as Yomitan-style readers
// let you arrange them. A dictionary is named as the panel's footer names it: a slot's title
// (JMdict, JMnedict) or, inside a merged file, each source's own name (DOJG and Donna share the
// grammar file).
//
// Stored in /.crosspoint/jp-dictionaries.txt, one line per dictionary in display order:
// "1<TAB>name" when shown, "0<TAB>name" when hidden. Dictionaries not listed are shown after the
// listed ones, so a newly installed dictionary appears without any setup.
class JapaneseDictionaryConfig {
 public:
  struct Item {
    std::string name;
    bool enabled = true;
  };

  // Reads the saved order. False when there is none (the defaults then apply).
  bool load();
  bool save() const;

  // The installed dictionaries, in the saved order, with new ones appended. Scans the grammar file
  // for its sources, so call it when the settings screen opens, not per lookup. Without a saved
  // order the names dictionary starts hidden: it mostly answers with readings of proper nouns.
  void refreshInstalled();

  // Position of a dictionary in the display order (lower first); unlisted names rank last.
  int rank(const std::string& name) const;
  bool enabled(const std::string& name) const;

  std::vector<Item>& items() { return items_; }
  const std::vector<Item>& items() const { return items_; }

  // The names the panel gives each dictionary slot when its files carry no title.
  static std::string vocabName();
  static std::string namesName();
  static std::string kanjiName();
  static std::string grammarName();

 private:
  std::vector<Item> items_;
};
