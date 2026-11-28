#pragma once

#include <cstddef>
#include <cstdint>

// Font slots for the vertical layout engine (ported from Matcha Reader). Vertical text in this
// firmware is drawn in the reader font, so every slot resolves to 0 ("the layout's own font").
namespace bookfonts {

constexpr size_t MAX_FAMILIES = 1;
constexpr uint8_t READER_SLOT = 31;

inline int fontIdForFamily(uint16_t /*familyKey*/) { return 0; }
inline bool isBookFont(int /*fontId*/) { return false; }
inline uint8_t slotForFamily(uint16_t /*familyKey*/) { return 0; }
inline uint8_t slotForFontId(int /*fontId*/) { return 0; }
inline int fontIdForSlot(uint8_t /*slot*/) { return 0; }

}  // namespace bookfonts
