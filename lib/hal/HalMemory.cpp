#include "HalMemory.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_heap_caps.h>
#include <sdkconfig.h>

#include <cstdint>

namespace {
HalMemory::HeapStats readHeapStats(uint32_t capabilities) {
  return {heap_caps_get_free_size(capabilities), heap_caps_get_total_size(capabilities),
          heap_caps_get_minimum_free_size(capabilities), heap_caps_get_largest_free_block(capabilities)};
}
}  // namespace

HalMemory::HeapStats HalMemory::getDefaultHeap() { return readHeapStats(MALLOC_CAP_DEFAULT); }

HalMemory::HeapStats HalMemory::getInternalHeap() { return readHeapStats(MALLOC_CAP_INTERNAL); }

HalMemory::HeapStats HalMemory::getPsramHeap() { return readHeapStats(MALLOC_CAP_SPIRAM); }

void HalMemory::PsramDeleter::operator()(uint8_t* buffer) const { heap_caps_free(buffer); }

HalMemory::PsramBuffer HalMemory::allocatePsram(size_t bytes) {
  // Capability allocation keeps resident dictionary indexes out of internal RAM; the owning
  // handle releases this block through the matching heap API.
  return PsramBuffer(static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
}

#if CONFIG_SPIRAM_USE_MALLOC
HalMemory::PreferPsramScope::PreferPsramScope() { heap_caps_malloc_extmem_enable(0); }
HalMemory::PreferPsramScope::~PreferPsramScope() {
  heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
}
#else
HalMemory::PreferPsramScope::PreferPsramScope() = default;
HalMemory::PreferPsramScope::~PreferPsramScope() = default;
#endif
#else
#include <cstdlib>

// Host builds (simulator, tests) have no PSRAM: callers keep their SD paths.
HalMemory::HeapStats HalMemory::getDefaultHeap() { return {0, 0, 0, 0}; }
HalMemory::HeapStats HalMemory::getInternalHeap() { return {0, 0, 0, 0}; }
HalMemory::HeapStats HalMemory::getPsramHeap() { return {0, 0, 0, 0}; }
void HalMemory::PsramDeleter::operator()(uint8_t* buffer) const { std::free(buffer); }
HalMemory::PsramBuffer HalMemory::allocatePsram(size_t) { return PsramBuffer(nullptr); }
HalMemory::PreferPsramScope::PreferPsramScope() = default;
HalMemory::PreferPsramScope::~PreferPsramScope() = default;
#endif
