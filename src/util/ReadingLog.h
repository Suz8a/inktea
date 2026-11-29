#pragma once

#include <cstdint>
#include <string>

// Per-book, per-day reading activity for Reading Insights: time, Japanese characters read,
// lookups and highlights, plus what each book is (from its metadata). Kept on the card in
// /.crosspoint/insights/ and independent of sync, which deletes the session journal it uploads.
namespace ReadingLog {
struct Day {
  uint32_t day = 0;  // readingStatsDayIndex
  uint32_t book = 0;
  uint32_t seconds = 0;
  uint32_t chars = 0;        // Japanese characters on the pages read
  uint32_t charSeconds = 0;  // the time those characters took
  uint32_t lookups = 0;
  uint32_t highlights = 0;
};

struct Book {
  uint32_t key = 0;
  std::string path, title, author, language, series, seriesIndex, genre;
};

uint32_t keyFor(const std::string& path);
// Accumulates in RAM; written every five minutes of reading and by flush().
void add(const Day& delta);
bool flush();

bool findBook(uint32_t key);
bool saveBook(const Book& book);
// Reads the book's metadata and records it, unless already recorded.
bool registerBook(const std::string& path);

// Streams the stored rows. Both flush pending activity first.
bool forEachDay(void (*visit)(void* context, const Day& day), void* context);
bool forEachBook(void (*visit)(void* context, const Book& book), void* context);

// Once: copies reading time from the session journal for the recently opened books, so the
// history from before this log existed appears too.
bool needsImport();
bool importHistory();
}  // namespace ReadingLog
