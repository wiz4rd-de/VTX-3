// AC-E14.2 (native only): 10 s of notes, CCs, program changes, commands (bank loads, slot selection, store,
// rename, file loads, snapshots, resets), state loads, host parameter changes, mode switches and rotary /
// stereo changes make zero allocations, locks or logs inside render() / midi() (and postFromAudio()).
//
// Hooks of this test binary: the replaced global operator new / delete (every form), and where the platform
// allows, malloc-family interposition (glibc: symbol interposition forwarding to __libc_*; macOS: the
// default malloc zone's function table). They count only inside a real-time scope (vtx3/rt_check.h:
// render(), midi() and postFromAudio() open one in test builds); locks and logs are counted by the core's
// rt::Mutex / rt::logMessage wrappers, the only ones project code uses (CTest rt_lint).
#include <catch2/catch_test_macros.hpp>

#if !defined(__EMSCRIPTEN__)

#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#include "common/harness.h"
#include "vtx3/command.h"
#include "vtx3/event.h"
#include "vtx3/rt_check.h"
#include "vtx3/state.h"
#include "vtx3/state_codec.h"

#if defined(_WIN32)
#include <malloc.h>
#endif
#if defined(__APPLE__)
#include <mach/mach.h>
#include <malloc/malloc.h>
#endif

namespace {

std::atomic<uint64_t> gNew{0}, gDelete{0}, gMalloc{0}, gFree{0};

inline void countNew() {
  if (vtx3::rt::inRealtime()) gNew.fetch_add(1, std::memory_order_relaxed);
}
inline void countDelete(void* p) {
  if (p != nullptr && vtx3::rt::inRealtime()) gDelete.fetch_add(1, std::memory_order_relaxed);
}
inline void countMalloc() {
  if (vtx3::rt::inRealtime()) gMalloc.fetch_add(1, std::memory_order_relaxed);
}
inline void countFree(void* p) {
  if (p != nullptr && vtx3::rt::inRealtime()) gFree.fetch_add(1, std::memory_order_relaxed);
}

void* allocate(std::size_t n) { return std::malloc(n != 0 ? n : 1); }

void* allocateAligned(std::size_t n, std::size_t align) {
  if (align < sizeof(void*)) align = sizeof(void*);
  n = n != 0 ? n : 1;
#if defined(_WIN32)
  return _aligned_malloc(n, align);
#else
  void* p = nullptr;
  return posix_memalign(&p, align, n) == 0 ? p : nullptr;
#endif
}

void releaseAligned(void* p) {
#if defined(_WIN32)
  _aligned_free(p);
#else
  std::free(p);
#endif
}

}  // namespace

// ---- replaced global allocation functions (all forms) ----------------------------------------------------
void* operator new(std::size_t n) {
  countNew();
  if (void* p = allocate(n)) return p;
  throw std::bad_alloc();
}
void* operator new[](std::size_t n) {
  countNew();
  if (void* p = allocate(n)) return p;
  throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
  countNew();
  return allocate(n);
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
  countNew();
  return allocate(n);
}
void* operator new(std::size_t n, std::align_val_t a) {
  countNew();
  if (void* p = allocateAligned(n, static_cast<std::size_t>(a))) return p;
  throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t a) {
  countNew();
  if (void* p = allocateAligned(n, static_cast<std::size_t>(a))) return p;
  throw std::bad_alloc();
}
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  countNew();
  return allocateAligned(n, static_cast<std::size_t>(a));
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  countNew();
  return allocateAligned(n, static_cast<std::size_t>(a));
}
void operator delete(void* p) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete[](void* p) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete[](void* p, std::size_t) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete[](void* p, const std::nothrow_t&) noexcept {
  countDelete(p);
  std::free(p);
}
void operator delete(void* p, std::align_val_t) noexcept {
  countDelete(p);
  releaseAligned(p);
}
void operator delete[](void* p, std::align_val_t) noexcept {
  countDelete(p);
  releaseAligned(p);
}
void operator delete(void* p, std::size_t, std::align_val_t) noexcept {
  countDelete(p);
  releaseAligned(p);
}
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept {
  countDelete(p);
  releaseAligned(p);
}
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept {
  countDelete(p);
  releaseAligned(p);
}
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept {
  countDelete(p);
  releaseAligned(p);
}

// ---- malloc-family interposition ---------------------------------------------------------------------------
#if defined(__GLIBC__) && !defined(__APPLE__) && !defined(VTX3_NO_MALLOC_HOOK)
#define VTX3_MALLOC_HOOK 1
// glibc supports replacing malloc by ELF symbol interposition; these forward to glibc's own allocator.
extern "C" {
void* __libc_malloc(std::size_t);
void __libc_free(void*);
void* __libc_calloc(std::size_t, std::size_t);
void* __libc_realloc(void*, std::size_t);
void* __libc_memalign(std::size_t, std::size_t);

void* malloc(std::size_t n) noexcept {
  countMalloc();
  return __libc_malloc(n);
}
void free(void* p) noexcept {
  countFree(p);
  __libc_free(p);
}
void* calloc(std::size_t a, std::size_t b) noexcept {
  countMalloc();
  return __libc_calloc(a, b);
}
void* realloc(void* p, std::size_t n) noexcept {
  countMalloc();
  return __libc_realloc(p, n);
}
void* memalign(std::size_t align, std::size_t n) noexcept {
  countMalloc();
  return __libc_memalign(align, n);
}
void* aligned_alloc(std::size_t align, std::size_t n) noexcept {
  countMalloc();
  return __libc_memalign(align, n);
}
int posix_memalign(void** out, std::size_t align, std::size_t n) noexcept {
  countMalloc();
  void* p = __libc_memalign(align, n);
  if (p == nullptr) return ENOMEM;
  *out = p;
  return 0;
}
}
namespace {
bool installMallocHook() { return true; }
}  // namespace

#elif defined(__APPLE__) && !defined(VTX3_NO_MALLOC_HOOK)
#define VTX3_MALLOC_HOOK 1
// macOS: malloc() dispatches through the default zone's function table; wrap its entries.
namespace {
struct ZoneFns {
  void* (*malloc)(malloc_zone_t*, std::size_t);
  void* (*calloc)(malloc_zone_t*, std::size_t, std::size_t);
  void* (*valloc)(malloc_zone_t*, std::size_t);
  void (*free)(malloc_zone_t*, void*);
  void* (*realloc)(malloc_zone_t*, void*, std::size_t);
  void* (*memalign)(malloc_zone_t*, std::size_t, std::size_t);
  void (*freeDefiniteSize)(malloc_zone_t*, void*, std::size_t);
  void (*tryFreeDefault)(malloc_zone_t*, void*);
  void* (*mallocWithOptions)(malloc_zone_t*, std::size_t, std::size_t, uint64_t);
  void* (*typeMalloc)(malloc_zone_t*, std::size_t, malloc_type_id_t);
  void* (*typeCalloc)(malloc_zone_t*, std::size_t, std::size_t, malloc_type_id_t);
  void* (*typeRealloc)(malloc_zone_t*, void*, std::size_t, malloc_type_id_t);
  void* (*typeMemalign)(malloc_zone_t*, std::size_t, std::size_t, malloc_type_id_t);
  void* (*typeMallocWithOptions)(malloc_zone_t*, std::size_t, std::size_t, uint64_t, malloc_type_id_t);
};
ZoneFns gZone{};

void* zMalloc(malloc_zone_t* z, std::size_t n) {
  countMalloc();
  return gZone.malloc(z, n);
}
void* zCalloc(malloc_zone_t* z, std::size_t a, std::size_t b) {
  countMalloc();
  return gZone.calloc(z, a, b);
}
void* zValloc(malloc_zone_t* z, std::size_t n) {
  countMalloc();
  return gZone.valloc(z, n);
}
void zFree(malloc_zone_t* z, void* p) {
  countFree(p);
  gZone.free(z, p);
}
void* zRealloc(malloc_zone_t* z, void* p, std::size_t n) {
  countMalloc();
  return gZone.realloc(z, p, n);
}
void* zMemalign(malloc_zone_t* z, std::size_t a, std::size_t n) {
  countMalloc();
  return gZone.memalign(z, a, n);
}
void zFreeDefiniteSize(malloc_zone_t* z, void* p, std::size_t n) {
  countFree(p);
  gZone.freeDefiniteSize(z, p, n);
}

void zTryFreeDefault(malloc_zone_t* z, void* p) {
  countFree(p);
  gZone.tryFreeDefault(z, p);
}
void* zMallocWithOptions(malloc_zone_t* z, std::size_t a, std::size_t n, uint64_t o) {
  countMalloc();
  return gZone.mallocWithOptions(z, a, n, o);
}
void* zTypeMalloc(malloc_zone_t* z, std::size_t n, malloc_type_id_t t) {
  countMalloc();
  return gZone.typeMalloc(z, n, t);
}
void* zTypeCalloc(malloc_zone_t* z, std::size_t a, std::size_t b, malloc_type_id_t t) {
  countMalloc();
  return gZone.typeCalloc(z, a, b, t);
}
void* zTypeRealloc(malloc_zone_t* z, void* p, std::size_t n, malloc_type_id_t t) {
  countMalloc();
  return gZone.typeRealloc(z, p, n, t);
}
void* zTypeMemalign(malloc_zone_t* z, std::size_t a, std::size_t n, malloc_type_id_t t) {
  countMalloc();
  return gZone.typeMemalign(z, a, n, t);
}
void* zTypeMallocWithOptions(malloc_zone_t* z, std::size_t a, std::size_t n, uint64_t o, malloc_type_id_t t) {
  countMalloc();
  return gZone.typeMallocWithOptions(z, a, n, o, t);
}

bool installMallocHook() {
  static const bool installed = [] {
    vm_address_t* zones = nullptr;
    unsigned count = 0;
    if (malloc_get_all_zones(mach_task_self(), nullptr, &zones, &count) != KERN_SUCCESS || count == 0) return false;
    malloc_zone_t* z = reinterpret_cast<malloc_zone_t*>(zones[0]);
    if (z == nullptr) return false;
    const vm_address_t page = reinterpret_cast<vm_address_t>(z) & ~static_cast<vm_address_t>(vm_page_size - 1);
    const vm_size_t len = (reinterpret_cast<vm_address_t>(z) + sizeof(malloc_zone_t)) - page;
    if (vm_protect(mach_task_self(), page, len, false, VM_PROT_READ | VM_PROT_WRITE) != KERN_SUCCESS) return false;
    gZone.malloc = z->malloc;
    gZone.calloc = z->calloc;
    gZone.valloc = z->valloc;
    gZone.free = z->free;
    gZone.realloc = z->realloc;
    z->malloc = zMalloc;
    z->calloc = zCalloc;
    z->valloc = zValloc;
    z->free = zFree;
    z->realloc = zRealloc;
    if (z->version >= 5 && z->memalign != nullptr) {
      gZone.memalign = z->memalign;
      z->memalign = zMemalign;
    }
    if (z->version >= 6 && z->free_definite_size != nullptr) {
      gZone.freeDefiniteSize = z->free_definite_size;
      z->free_definite_size = zFreeDefiniteSize;
    }
    if (z->version >= 13 && z->try_free_default != nullptr) {
      gZone.tryFreeDefault = z->try_free_default;
      z->try_free_default = zTryFreeDefault;
    }
    if (z->version >= 15 && z->malloc_with_options != nullptr) {
      gZone.mallocWithOptions = z->malloc_with_options;
      z->malloc_with_options = zMallocWithOptions;
    }
    if (z->version >= 16) {
      if (z->malloc_type_malloc != nullptr) {
        gZone.typeMalloc = z->malloc_type_malloc;
        z->malloc_type_malloc = zTypeMalloc;
      }
      if (z->malloc_type_calloc != nullptr) {
        gZone.typeCalloc = z->malloc_type_calloc;
        z->malloc_type_calloc = zTypeCalloc;
      }
      if (z->malloc_type_realloc != nullptr) {
        gZone.typeRealloc = z->malloc_type_realloc;
        z->malloc_type_realloc = zTypeRealloc;
      }
      if (z->malloc_type_memalign != nullptr) {
        gZone.typeMemalign = z->malloc_type_memalign;
        z->malloc_type_memalign = zTypeMemalign;
      }
      if (z->malloc_type_malloc_with_options != nullptr) {
        gZone.typeMallocWithOptions = z->malloc_type_malloc_with_options;
        z->malloc_type_malloc_with_options = zTypeMallocWithOptions;
      }
    }
    return true;
  }();
  return installed;
}
}  // namespace

#else
#define VTX3_MALLOC_HOOK 0
namespace {
bool installMallocHook() { return false; }
}  // namespace
#endif

// -----------------------------------------------------------------------------------------------------------

using namespace vtx3;
using namespace vtx3test;

namespace {

struct Totals {
  uint64_t news, deletes, mallocs, frees, locks, logs;
};

void resetCounts() {
  gNew = gDelete = gMalloc = gFree = 0;
  rt::resetRealtimeCounters();
}

Totals counts() {
  const rt::Counters c = rt::realtimeCounters();
  return {gNew.load(), gDelete.load(), gMalloc.load(), gFree.load(), c.locks, c.logs};
}

void drain(Instrument& inst) {
  Event e;
  while (inst.pollEvent(e)) {
  }
}

void postAll(Instrument& inst, const Command& c) {
  while (!inst.post(c)) {
    // The queue is drained by the next render; a full queue never happens with this workload.
    float l[64], r[64];
    inst.render(l, r, 64);
    drain(inst);
  }
}

NamedRegistration registration(int seed, const char* name) {
  NamedRegistration r = initRegistration();
  for (int i = 0; i < kNumRegistrationFields; ++i) {
    const ParamInfo& pi = paramInfo(paramAt(i));
    r.reg.field[i] = static_cast<uint8_t>(pi.min + (seed * 7 + i * 13) % (pi.max - pi.min + 1));
  }
  r.nameLen = static_cast<uint8_t>(std::strlen(name));
  std::memset(r.name, 0, sizeof r.name);
  std::memcpy(r.name, name, r.nameLen);
  return r;
}

}  // namespace

TEST_CASE("AC-E14.2 the allocation, lock and log hooks see what happens inside a real-time scope (check of the check)",
          "[engine][realtime][native]") {
  const bool mallocHook = installMallocHook();
  void* (*volatile newFn)(std::size_t) = &::operator new;
  void (*volatile deleteFn)(void*) noexcept = &::operator delete;
  void* (*volatile mallocFn)(std::size_t) = &std::malloc;
  void (*volatile freeFn)(void*) = &std::free;
  resetCounts();
  {
    const rt::RealtimeScope scope;
    deleteFn(newFn(24));
    freeFn(mallocFn(24));
    rt::Mutex m;
    { const rt::LockGuard g(m); }
    rt::logMessage("AC-E14.2 check of the check: this log line is expected");
  }
  // Outside a scope nothing is counted.
  deleteFn(newFn(24));
  const Totals t = counts();
  INFO("malloc interposition " << (mallocHook ? "active" : "not available on this platform"));
  CHECK(t.news == 1);
  CHECK(t.deletes == 1);
  CHECK(t.locks == 1);
  CHECK(t.logs == 1);
  if (mallocHook) {
    CHECK(t.mallocs >= 1);
    CHECK(t.frees >= 1);
  }
#if defined(__GLIBC__) || defined(__APPLE__)
  CHECK(mallocHook);
#endif
}

TEST_CASE("AC-E14.2 10 s of notes, CCs, commands, mode switches: zero allocations, locks or logs in render()/midi()",
          "[engine][realtime][native]") {
  installMallocHook();
  const int fs = 48000, block = 128;
  auto inst = makeTestInstrument(fs, {{Param::U3, 8}, {Param::U4, 6}, {Param::L3, 8}, {Param::P4, 1}, {Param::KC, 80},
                                      {Param::OD, 40}, {Param::RO, 1}});
  StateBlob saved;
  inst->saveState(saved);
  const int blocks = 10 * fs / block;   // 10 s
  const int ccs[] = {16, 17, 18, 19, 20, 21, 22, 23, 24, 70, 71, 72, 73, 74, 75, 76, 77, 78, 80, 81, 82, 83,
                     84, 85, 86, 87, 88, 89, 90, 1, 64, 7, 11, 120, 123, 2, 100};
  const int nCcs = static_cast<int>(sizeof ccs / sizeof ccs[0]);
  std::vector<float> l(block), r(block);
  uint32_t x = 2463534242u;
  auto rnd = [&]() {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
  };
  int64_t renders = 0;
  resetCounts();
  for (int b = 0; b < blocks; ++b) {
    // --- MIDI (applied at frame boundaries inside render) ---
    const int ch = static_cast<int>(rnd() % 2u);
    const uint8_t note = static_cast<uint8_t>(36 + rnd() % 61u);
    const uint8_t on[3] = {static_cast<uint8_t>(0x90 | ch), note, 100};
    inst->midi(on, 3, static_cast<int>(rnd() % block));
    if (b % 3 == 0) {
      const uint8_t off[3] = {static_cast<uint8_t>(0x80 | (rnd() % 2u)), static_cast<uint8_t>(36 + rnd() % 61u), 0};
      inst->midi(off, 3, static_cast<int>(rnd() % block));
    }
    if (b % 2 == 0) {
      const uint8_t cc[3] = {static_cast<uint8_t>(0xB0 | (rnd() % 3u)), static_cast<uint8_t>(ccs[(b / 2) % nCcs]),
                             static_cast<uint8_t>(rnd() % 128u)};
      inst->midi(cc, 3, 5);
    }
    if (b % 97 == 0) {
      const uint8_t pc[2] = {0xC0, static_cast<uint8_t>((b / 97) % 70)};   // 64..69 are ignored
      inst->midi(pc, 2, 0);
    }
    if (b % 41 == 0) {
      const uint8_t mixed[] = {0x90, 60, 90, 0xF8, 64, 90, 0xE0, 0, 64, 0xF0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                               13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 0xF7, 0x80, 60, 0};
      inst->midi(mixed, static_cast<int>(sizeof mixed), 17);
    }
    // --- host parameter changes from the audio thread ---
    if (b % 10 == 0) inst->postFromAudio(Command::setParam(paramAt(static_cast<int>(rnd() % 32u)), static_cast<int>(rnd() % 128u), Source::Host));
    // --- commands from the producer thread (applied inside render) ---
    switch (b % 50) {
      case 0: postAll(*inst, Command::setParam(Param::Mode, (b / 375) % 2)); break;   // mode switch every ~1 s
      case 3: postAll(*inst, Command::setParam(Param::RotaryOutput, (b / 300) % 2)); break;
      case 5: postAll(*inst, Command::setParam(Param::TopFilters, (b / 150) % 2)); break;
      case 6: postAll(*inst, Command::setParam(Param::RF, (b / 50) % 2)); break;
      case 9: postAll(*inst, Command::setParam(Param::RO, (b / 100) % 2)); break;
      case 12: postAll(*inst, Command::simple(CommandType::SelectSlot, 1 + static_cast<int>(rnd() % 64u))); break;
      case 15: postAll(*inst, Command::simple(CommandType::SelectNextSlot)); break;
      case 18: postAll(*inst, Command::simple(CommandType::Store)); break;
      case 21: postAll(*inst, Command::simple(CommandType::StoreHere, 2 + static_cast<int>(rnd() % 63u))); break;
      case 24: {
        static const char kRaw[] = "Organ \xC3\xA9\xF0\x9F\x98\x80 abcdefghijklm";
        postAll(*inst, Command::rename(1 + static_cast<int>(rnd() % 64u), kRaw, sizeof kRaw - 1));
        break;
      }
      case 27: postAll(*inst, Command::simple(CommandType::CopySlot, 2, 10)); break;
      case 30: {
        Command c = Command::simple(CommandType::LoadRegistration);
        c.payload.reg = registration(b, "LOADED");
        postAll(*inst, c);
        break;
      }
      case 33: postAll(*inst, Command::simple(CommandType::RequestSnapshot, b)); break;
      case 36: postAll(*inst, Command::keyboardNote(48 + b % 24, (b / 50) % 2 == 0)); break;
      case 38: postAll(*inst, Command::simple(CommandType::KeyboardFootswitch)); break;
      case 40: postAll(*inst, Command::setParam(Param::TrimSlowHigh, 20 + static_cast<int>(rnd() % 180u))); break;
      case 42: postAll(*inst, Command::simple(CommandType::ResetAllTrims)); break;
      case 44: postAll(*inst, Command::setParam(Param::Tune, static_cast<int>(rnd() % 128u))); break;
      case 46: postAll(*inst, Command::setParam(Param::UpperChannel, static_cast<int>(rnd() % 17u))); break;
      case 48: postAll(*inst, Command::simple(b % 200 == 48 ? CommandType::ReleaseMidiKeys : CommandType::ReleaseKeyboardKeys)); break;
      default: break;
    }
    if (b == 1000 || b == 3000) {
      // A whole bank load: Begin, 64 parts, Commit.
      postAll(*inst, Command::simple(CommandType::LoadBankBegin));
      for (int s = 1; s <= kNumSlots; ++s) {
        Command c = Command::simple(CommandType::LoadBankPart, s);
        c.payload.reg = registration(s + b, "BANK");
        postAll(*inst, c);
      }
      postAll(*inst, Command::simple(CommandType::LoadBankCommit));
    }
    if (b == 2000) postAll(*inst, Command::simple(CommandType::ResetState, 1));
    if (b == 2500) inst->loadState(saved);   // decoded here, applied inside render
    inst->render(l.data(), r.data(), block);
    ++renders;
    drain(*inst);
  }
  const Totals t = counts();
  INFO(renders << " renders: " << t.news << " news, " << t.deletes << " deletes, " << t.mallocs << " mallocs, " << t.frees
               << " frees, " << t.locks << " locks, " << t.logs << " logs inside render()/midi()");
  CHECK(renders == blocks);
  CHECK(t.news == 0);
  CHECK(t.deletes == 0);
  CHECK(t.mallocs == 0);
  CHECK(t.frees == 0);
  CHECK(t.locks == 0);
  CHECK(t.logs == 0);
}

#endif  // !__EMSCRIPTEN__
