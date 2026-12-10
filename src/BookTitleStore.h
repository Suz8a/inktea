#pragma once
#include <string>
#include <vector>

// Titles the user typed for the Home screen, by full book path. They replace the title from the
// book's metadata on Home only; the book file and its cache are never touched.
// Kept in /.crosspoint/book-titles.txt, one "path<TAB>title" per line.
class BookTitleStore {
 public:
  static constexpr size_t kMaxTitles = 300;

  static BookTitleStore& instance();

  // The saved title, or an empty string when the book has none.
  const std::string& get(const std::string& path);
  bool has(const std::string& path);
  // An empty title removes the entry. Tabs and line breaks are turned into spaces. Saved at once.
  bool set(const std::string& path, const std::string& title);
  void remove(const std::string& path);
  // Keeps the title when a book is renamed or moved.
  void move(const std::string& oldPath, const std::string& newPath);

 private:
  struct Entry {
    std::string path;
    std::string title;
  };
  std::vector<Entry> entries_;
  bool loaded_ = false;
  void ensureLoaded();
  bool save() const;
};

#define BOOK_TITLES BookTitleStore::instance()
