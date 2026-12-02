#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

class HalMemory {
 public:
  struct HeapStats {
    size_t freeBytes;
    size_t totalBytes;
    size_t minFreeBytes;
    size_t largestBlockBytes;
  };

  struct PsramDeleter {
    void operator()(uint8_t* buffer) const;
  };
  using PsramBuffer = std::unique_ptr<uint8_t[], PsramDeleter>;
  // Never falls back to internal RAM. Null on allocation failure or absent PSRAM.
  static PsramBuffer allocatePsram(size_t bytes);

  // While one is alive, malloc and new place blocks of every size in PSRAM first (internal heap
  // only when PSRAM is full), not just those above CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL. For data
  // kept a long time in many small blocks, which would otherwise use up internal heap. It applies
  // to all tasks, so keep it short. No effect without PSRAM; capability allocations are unchanged.
  class PreferPsramScope {
   public:
    PreferPsramScope();
    ~PreferPsramScope();
    PreferPsramScope(const PreferPsramScope&) = delete;
    PreferPsramScope& operator=(const PreferPsramScope&) = delete;
  };

  // Default-capability memory includes PSRAM when registered with the allocator.
  static HeapStats getDefaultHeap();
  static HeapStats getInternalHeap();
  static HeapStats getPsramHeap();
  // Whether this board has PSRAM to use. Constant false on builds without it, so the code it guards
  // compiles out there.
#ifdef BOARD_HAS_PSRAM
  static bool hasPsram() { return getPsramHeap().totalBytes > 0; }
#else
  static constexpr bool hasPsram() { return false; }
#endif
};
