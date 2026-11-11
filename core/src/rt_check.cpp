// Test-build counters of vcx3/rt_check.h (AC-E14.2). Lock-free and allocation-free: the test binary's
// allocation hooks call inRealtime() from inside operator new and malloc.
#include "vcx3/rt_check.h"

#if VCX3_TEST_BUILD

#include <atomic>

namespace vcx3::rt {

namespace {
std::atomic<int> gDepth{0};
std::atomic<uint64_t> gLocks{0};
std::atomic<uint64_t> gLogs{0};
}  // namespace

void enterRealtime() { gDepth.fetch_add(1, std::memory_order_relaxed); }
void leaveRealtime() { gDepth.fetch_sub(1, std::memory_order_relaxed); }
bool inRealtime() { return gDepth.load(std::memory_order_relaxed) > 0; }

void noteLock() {
  if (inRealtime()) gLocks.fetch_add(1, std::memory_order_relaxed);
}

void noteLog() {
  if (inRealtime()) gLogs.fetch_add(1, std::memory_order_relaxed);
}

Counters realtimeCounters() {
  Counters c;
  c.locks = gLocks.load(std::memory_order_relaxed);
  c.logs = gLogs.load(std::memory_order_relaxed);
  return c;
}

void resetRealtimeCounters() {
  gLocks.store(0, std::memory_order_relaxed);
  gLogs.store(0, std::memory_order_relaxed);
}

}  // namespace vcx3::rt

#endif
