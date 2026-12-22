// AC-E1.3 golden renders (R-E14): default-bank slots 2-9, each with its rotary as stored and with RO on / RF
// FAST, set before prepare() at 48 kHz; note-ons for keys 13, 25, 29, 32 at sample 0, note-offs at 48 000,
// 72 000 samples. The SHA-256 of the interleaved little-endian float32 output must equal the committed hash in
// tests/golden/ac_e1_3_hashes.txt on every OS and under WASM. A native-only companion checks that the renders
// do not depend on the flush-to-zero / denormals-are-zero mode a host may set on its audio thread.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vtx3/command.h"
#include "vtx3/instrument.h"

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#include <xmmintrin.h>
#define VTX3_TEST_FTZ_X86 1
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#define VTX3_TEST_FTZ_ARM64 1
#endif

using namespace vtx3;
using namespace vtx3test;

namespace {

constexpr int64_t kGoldenSamples = 72000;
constexpr int64_t kNoteOffAt = 48000;
constexpr int kGoldenKeys[4] = {13, 25, 29, 32};

struct GoldenCase {
  int slot;
  bool fast;   // false: rotary as stored; true: RO on, RF FAST
};

std::vector<GoldenCase> goldenCases() {
  std::vector<GoldenCase> c;
  for (int slot = 2; slot <= 9; ++slot) {
    c.push_back({slot, false});
    c.push_back({slot, true});
  }
  return c;
}

const char* variantName(bool fast) { return fast ? "fast" : "stored"; }

// The first-run state (default bank, Single, Mono, volume 100, ...), the slot selected and the rotary
// variant set before prepare(), so no ramp is running; then the four notes on channel 1.
Stereo renderGolden(const GoldenCase& g, int block) {
  std::unique_ptr<Instrument> inst(new Instrument(48000.0, 512));
  REQUIRE(inst->post(Command::simple(CommandType::SelectSlot, g.slot, 0, Source::Panel)));
  if (g.fast) {
    REQUIRE(inst->post(Command::setParam(Param::RO, 1, Source::Panel)));
    REQUIRE(inst->post(Command::setParam(Param::RF, 1, Source::Panel)));
  }
  inst->idle();
  drainEvents(*inst);
  inst->prepare(48000.0, 512);
  drainEvents(*inst);
  std::vector<TimedMidi> midi;
  for (int k : kGoldenKeys) midi.push_back({0, {0x90, static_cast<uint8_t>(noteOfKey(k)), 100}});
  for (int k : kGoldenKeys) midi.push_back({kNoteOffAt, {0x80, static_cast<uint8_t>(noteOfKey(k)), 0}});
  return renderStream(*inst, midi, kGoldenSamples, block);
}

// tests/golden/ac_e1_3_hashes.txt: "<slot> <stored|fast> <sha256>" per line, '#' comments.
std::string goldenHash(const GoldenCase& g) {
  std::istringstream in{std::string(goldenText("ac_e1_3_hashes"))};
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ls(line);
    int slot = 0;
    std::string variant, sha;
    ls >> slot >> variant >> sha;
    if (slot == g.slot && variant == variantName(g.fast)) return sha;
  }
  return {};
}

bool finite(const std::vector<float>& v) {
  for (float x : v)
    if (!std::isfinite(x)) return false;
  return true;
}

#if VTX3_TEST_FTZ_X86 || VTX3_TEST_FTZ_ARM64
// Sets flush-to-zero (and, on x86, denormals-are-zero) for the calling thread while in scope, as hosts and
// JUCE's ScopedNoDenormals do on an audio thread.
class ScopedFlushToZero {
public:
  ScopedFlushToZero() {
#if VTX3_TEST_FTZ_X86
    saved_ = _mm_getcsr();
    _mm_setcsr(saved_ | 0x8040u);   // FTZ (bit 15) | DAZ (bit 6)
#else
    uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    saved_ = fpcr;
    fpcr |= uint64_t{1} << 24;      // FZ
    __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr) : "memory");
#endif
  }
  ~ScopedFlushToZero() {
#if VTX3_TEST_FTZ_X86
    _mm_setcsr(static_cast<unsigned>(saved_));
#else
    __asm__ __volatile__("msr fpcr, %0" : : "r"(saved_) : "memory");
#endif
  }
  ScopedFlushToZero(const ScopedFlushToZero&) = delete;
  ScopedFlushToZero& operator=(const ScopedFlushToZero&) = delete;

private:
  uint64_t saved_ = 0;
};
#endif

}  // namespace

TEST_CASE("AC-E1.3 goldens: default-bank slots 2-9 x rotary as stored / RO on with RF FAST hash to the committed SHA-256",
          "[engine][golden]") {
  for (const GoldenCase& g : goldenCases()) {
    const Stereo s = renderGolden(g, 512);
    REQUIRE(s.L.size() == static_cast<std::size_t>(kGoldenSamples));
    const std::string sha = sha256Interleaved(s.L, s.R);
    INFO("slot " << g.slot << " " << variantName(g.fast) << ": " << sha);
    CHECK(finite(s.L));
    CHECK(finite(s.R));
    CHECK(peak(std::vector<double>(s.L.begin(), s.L.end())) > 1e-3);   // the chord sounds
    CHECK(sha == goldenHash(g));
  }
}

#if VTX3_TEST_FTZ_X86 || VTX3_TEST_FTZ_ARM64
TEST_CASE("AC-E1.3 goldens do not depend on the host's flush-to-zero / denormals-are-zero mode (R-E14)",
          "[engine][golden][native]") {
  for (const GoldenCase& g : goldenCases()) {
    std::string sha;
    {
      ScopedFlushToZero ftz;
      const Stereo s = renderGolden(g, 64);
      sha = sha256Interleaved(s.L, s.R);
    }
    INFO("slot " << g.slot << " " << variantName(g.fast) << " with FTZ: " << sha);
    CHECK(sha == goldenHash(g));
  }
}
#endif
