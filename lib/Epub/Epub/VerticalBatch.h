#pragma once

#include <Arduino.h>
#ifdef BOARD_HAS_PSRAM
#include <HalMemory.h>
#endif

#include <algorithm>
#include <cstddef>
#include <cstdint>

// How much of a paragraph the vertical layout sees at once, and where its buffers come from.
namespace vertical_batch {

// The layout cannot see past one streamed batch (a word or a bracket split across the boundary
// is set without its other half). Boards with PSRAM stream 4x more text per batch: the text and
// stream buffers grow past 4 KB and are placed in PSRAM. The run count is not scaled: each run's
// strings are small blocks that stay in internal heap. 4x keeps a batch at half of the 16 KB
// paragraph limit, which would otherwise cut long paragraphs into columns.
#ifdef BOARD_HAS_PSRAM
inline constexpr size_t kScale = 4;
#else
inline constexpr size_t kScale = 1;
#endif

// The largest block an allocation of `bytes` can get, or at least `bytes` when one fits.
// ESP.getMaxAllocHeap() counts internal heap only; on PSRAM boards malloc places large blocks in
// PSRAM and falls back to it for a small one that internal heap cannot serve, so PSRAM counts for
// every size. Counting internal heap alone for small blocks refused them once a chapter had used up
// internal heap, with megabytes of PSRAM free: pages broke after one column and chapters lost text,
// or all of it. PSRAM is asked only when internal heap is short, since measuring it walks its blocks.
inline uint32_t largestBlockFor(const size_t bytes) {
  const uint32_t internal = ESP.getMaxAllocHeap();
#ifdef BOARD_HAS_PSRAM
  if (internal < bytes) {
    return std::max<uint32_t>(internal, static_cast<uint32_t>(HalMemory::getPsramHeap().largestBlockBytes));
  }
#else
  (void)bytes;
#endif
  return internal;
}

// While alive, new blocks go to PSRAM first, whatever their size (HalMemory::PreferPsramScope).
#ifdef BOARD_HAS_PSRAM
using PreferPsramScope = HalMemory::PreferPsramScope;
#else
struct PreferPsramScope {
  PreferPsramScope() {}  // user-provided, so a scope variable is not reported unused
};
#endif

}  // namespace vertical_batch
