#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Words saved from Japanese lookups for study, kept across books in one tab-separated file.
// Nothing loads the whole file: it is streamed line by line.
struct JapaneseStudyWord {
  uint32_t time = 0;
  std::string headword, reading, surface, meaning, dictionary, sentence, book;
};

class JapaneseStudyWords {
 public:
  static constexpr const char* kPath = "/.crosspoint/jp-study-words.tsv";
  static constexpr const char* kExportPath = "/Japanese Study Words.txt";
  static constexpr size_t kMaxWords = 2000;
  enum class AddResult : uint8_t { Added, AlreadySaved, Full, Failed };

  static AddResult add(const JapaneseStudyWord& word);
  static bool contains(const std::string& headword, const std::string& reading);
  // File offsets of the saved words, oldest first.
  static bool buildIndex(std::vector<uint32_t>& offsets);
  static bool readAt(uint32_t offset, JapaneseStudyWord& out);
  static bool removeAt(uint32_t offset);
  // Writes a text file Anki imports (File > Import). count receives the number of words.
  static bool exportAnki(int& count);
  // When the words were last exported (0 for never).
  static uint32_t lastExportTime();
  static bool forEach(void (*visit)(void* context, const JapaneseStudyWord& word), void* context);
};
