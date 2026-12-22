// Real-time safety checks (R-E14, AC-E14.2). Project code locks and logs only through this header:
// vtx3::rt::Mutex (with std::lock_guard / rt::LockGuard) and vtx3::rt::logMessage(). In release builds they
// are the plain operations (std::mutex, a line on stderr). In test builds (VTX3_TEST_BUILD=1) every lock and
// log made inside a real-time scope is counted; render(), midi() and postFromAudio() open such a scope, so a
// test can assert that the audio-thread entry points never lock or log. The test binary's allocation hooks use
// inRealtime() to count allocations in the same scopes. A CTest lint (tests/check_rt.cmake) rejects direct
// mutexes and console output elsewhere in core/.
#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <mutex>

namespace vtx3::rt {

#if VTX3_TEST_BUILD
// Test builds only. The scope depth is process-wide (tests drive the audio-thread calls from one thread).
void enterRealtime();
void leaveRealtime();
bool inRealtime();   // true inside render(), midi(), postFromAudio() or a test's RealtimeScope
void noteLock();     // counted when inRealtime()
void noteLog();      // counted when inRealtime()
struct Counters {
  uint64_t locks = 0;
  uint64_t logs = 0;
};
Counters realtimeCounters();   // locks and logs inside real-time scopes since the last reset
void resetRealtimeCounters();
#endif

// Marks an audio-thread entry point (no-op in release builds).
class RealtimeScope {
public:
#if VTX3_TEST_BUILD
  RealtimeScope() { enterRealtime(); }
  ~RealtimeScope() { leaveRealtime(); }
#else
  RealtimeScope() = default;
#endif
  RealtimeScope(const RealtimeScope&) = delete;
  RealtimeScope& operator=(const RealtimeScope&) = delete;
};

// A mutex for project code (never on the audio thread).
class Mutex {
public:
  void lock() {
    note();
    m_.lock();
  }
  bool try_lock() {
    note();
    return m_.try_lock();
  }
  void unlock() { m_.unlock(); }

private:
  static void note() {
#if VTX3_TEST_BUILD
    noteLock();
#endif
  }
  std::mutex m_;
};

using LockGuard = std::lock_guard<Mutex>;

// A printf-style diagnostic line on stderr for project code (never on the audio thread).
inline void logMessage(const char* format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

inline void logMessage(const char* format, ...) {
#if VTX3_TEST_BUILD
  noteLog();
#endif
  std::va_list args;
  va_start(args, format);
  std::vfprintf(stderr, format, args);
  va_end(args);
  std::fputc('\n', stderr);
}

}  // namespace vtx3::rt
