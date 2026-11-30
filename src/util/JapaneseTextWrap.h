#pragma once

#include <Utf8.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Line breaking for dictionary entries. Measuring text costs a font lookup per character, so a line
// is found by trying a few lengths rather than by measuring it again after every added character.
namespace JapaneseTextWrap {

// measure(const std::string&) -> width in pixels, never smaller for a longer prefix.
// isJapanese(uint32_t) -> true when a line may break before this character.
// emit(std::string) receives the lines in order. Latin text breaks at the last space.
template <typename Measure, typename IsJapanese, typename Emit>
void wrap(const std::string& text, const int maxWidth, const Measure& measure, const IsJapanese& isJapanese,
          const Emit& emit) {
  std::vector<size_t> starts;  // byte offset of each character, then the end of the text
  std::vector<uint32_t> chars;
  starts.reserve(text.size() + 1);
  chars.reserve(text.size());
  const auto* begin = reinterpret_cast<const unsigned char*>(text.c_str());
  const auto* p = begin;
  while (true) {
    const auto* at = p;
    const uint32_t cp = utf8NextCodepoint(&p);
    if (!cp) {
      starts.push_back(static_cast<size_t>(at - begin));
      break;
    }
    starts.push_back(static_cast<size_t>(at - begin));
    chars.push_back(cp);
  }
  const size_t count = chars.size();
  const auto slice = [&](const size_t from, const size_t to) {
    return text.substr(starts[from], starts[to] - starts[from]);
  };

  size_t from = 0;
  size_t guess = 16;  // characters in the previous line, where the search for this one starts
  while (from < count) {
    // The longest run from `from` that fits; one character always does. Step outwards from the
    // guess, in either direction, until the length is bracketed, then halve the gap.
    size_t fits = from + 1;
    size_t tooLong = count + 1;
    const size_t first = std::min(count, from + std::max<size_t>(guess, 1));
    if (measure(slice(from, first)) <= maxWidth) {
      fits = first;
      for (size_t step = 1; fits < count; step *= 2) {
        const size_t probe = std::min(count, fits + step);
        if (measure(slice(from, probe)) > maxWidth) {
          tooLong = probe;
          break;
        }
        fits = probe;
      }
    } else {
      tooLong = first;
      for (size_t step = 1; tooLong > from + step + 1; step *= 2) {
        const size_t probe = tooLong - step;
        if (measure(slice(from, probe)) <= maxWidth) {
          fits = probe;
          break;
        }
        tooLong = probe;
      }
    }
    while (tooLong <= count && tooLong > fits + 1) {
      const size_t middle = fits + (tooLong - fits) / 2;
      if (measure(slice(from, middle)) <= maxWidth) {
        fits = middle;
      } else {
        tooLong = middle;
      }
    }
    if (fits == count) {
      emit(slice(from, count));
      return;
    }
    // chars[fits] is the first character that does not fit.
    const uint32_t overflow = chars[fits];
    size_t space = fits;
    while (space > from && chars[space - 1] != ' ') --space;
    // space - 1 is the last space in the line, when space > from.
    if (overflow != ' ' && space > from + 1 && !isJapanese(overflow)) {
      emit(slice(from, space - 1));
      guess = fits - from;
      from = space;
    } else {
      emit(slice(from, fits));
      guess = fits - from;
      from = overflow == ' ' ? fits + 1 : fits;
    }
  }
}

}  // namespace JapaneseTextWrap
