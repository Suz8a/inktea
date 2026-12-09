#pragma once
#include <string>
#include <vector>

// Books the user starred, by full path (like the reading cache, moving or renaming a book makes it a new book).
// Kept in /.crosspoint/favorite-books.txt, one path per line, so the settings file format is unchanged.
class FavoriteBooksStore {
 public:
  static constexpr size_t kMaxBooks = 300;

  static FavoriteBooksStore& instance();

  bool contains(const std::string& path);
  // Returns the new state (true = now a favorite). The list is saved at once.
  bool toggle(const std::string& path);
  void remove(const std::string& path);
  size_t count();

 private:
  std::vector<std::string> paths_;
  bool loaded_ = false;
  void ensureLoaded();
  bool save() const;
};

#define FAVORITE_BOOKS FavoriteBooksStore::instance()
