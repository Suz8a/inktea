#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// The sentence of Japanese text around a byte position: from after the previous 。！？ (and any
// closing bracket that follows it) to the next one inclusive. Long sentences are cut to about
// maxCps characters, keeping the hit inside. Pure logic.
namespace JapaneseSentence {
inline size_t nextCodepoint(const std::string_view text, const size_t at, uint32_t& cp) {
  const auto lead = static_cast<uint8_t>(text[at]);
  const size_t length = lead < 0x80 ? 1 : (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 1;
  if (at + length > text.size()) {
    cp = 0xFFFD;
    return text.size();
  }
  cp = length == 1 ? lead : lead & (0x7F >> length);
  for (size_t i = 1; i < length; ++i) cp = (cp << 6) | (static_cast<uint8_t>(text[at + i]) & 0x3F);
  return at + length;
}

inline bool isEnd(const uint32_t cp) { return cp == 0x3002 || cp == 0xFF01 || cp == 0xFF1F || cp == '!' || cp == '?'; }
inline bool isClose(const uint32_t cp) { return cp == 0x300D || cp == 0x300F || cp == 0xFF09 || cp == ')'; }

inline std::string extract(const std::string_view text, size_t hit, const size_t maxCps = 120) {
  if (text.empty()) return {};
  if (hit >= text.size()) hit = text.size() - 1;
  size_t start = 0;
  size_t end = text.size();
  bool ended = false;
  uint32_t cp = 0;
  for (size_t at = 0; at < text.size();) {
    const size_t next = nextCodepoint(text, at, cp);
    if (ended && !isEnd(cp) && !isClose(cp)) {
      if (at > hit) {
        end = at;
        break;
      }
      start = at;
      ended = false;
    }
    if (isEnd(cp)) ended = true;
    at = next;
  }
  // Drop the paragraph indent (ideographic or ASCII spaces).
  while (start < end) {
    const size_t next = nextCodepoint(text, start, cp);
    if (cp != 0x3000 && cp != ' ') break;
    start = next;
  }
  // Keep at most maxCps characters, starting no later than shortly before the hit.
  size_t beforeHit = 0;
  for (size_t at = start; at < hit && at < end; ++beforeHit) at = nextCodepoint(text, at, cp);
  for (size_t skip = beforeHit > maxCps * 2 / 3 ? beforeHit - maxCps * 2 / 3 : 0; skip > 0; --skip) {
    start = nextCodepoint(text, start, cp);
  }
  size_t cut = start;
  for (size_t count = 0; cut < end && count < maxCps; ++count) cut = nextCodepoint(text, cut, cp);
  return std::string(text.substr(start, cut - start));
}
}  // namespace JapaneseSentence
