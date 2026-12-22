// VTX-3 render benchmark (SPEC §9.1, AC-N1.1). The same source is built natively (target vtx3_bench) and with
// emcc (run under Node); both link the release core `vtx3_core`.
//
// Load: Dual mode, 20 keys held on each manual, all 18 drawbars at 8, percussion 4' and 2 2/3' on, OD 127,
// rotary on, Stereo, 48 kHz; 10 s rendered in 128-sample blocks. Each run starts from prepare(), so every
// run renders the same samples. The result is the median of 5 runs, reported as % of real time and as
// microseconds per 128-sample block.
//
//   vtx3_bench [--runs N] [--seconds S] [--limit PERCENT]
//
// Exit status: 0 if the median is below the limit (native 15 %, WASM 50 % of real time by default), 1 if
// not, 2 on a usage error.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "vtx3/command.h"
#include "vtx3/event.h"
#include "vtx3/instrument.h"
#include "vtx3/params.h"

namespace {

constexpr int kRate = 48000;
constexpr int kBlock = 128;
constexpr int kKeysPerManual = 20;
#if defined(__EMSCRIPTEN__)
constexpr const char* kBuild = "wasm";
constexpr double kDefaultLimitPercent = 50.0;   // §9.1 WASM benchmark
#else
constexpr const char* kBuild = "native";
constexpr double kDefaultLimitPercent = 15.0;   // §9.1 native benchmark
#endif

void drain(vtx3::Instrument& inst) {
  vtx3::Event e;
  while (inst.pollEvent(e)) {
  }
}

void set(vtx3::Instrument& inst, vtx3::Param p, int v) {
  while (!inst.post(vtx3::Command::setParam(p, v, vtx3::Source::Test))) inst.idle();
}

// The §9.1 registration, applied before prepare() so no ramp runs.
void configure(vtx3::Instrument& inst) {
  using vtx3::Param;
  set(inst, Param::Mode, 1);
  for (int f = 0; f < vtx3::kNumDrawbars; ++f) {
    set(inst, vtx3::upperDrawbar(f), 8);
    set(inst, vtx3::lowerDrawbar(f), 8);
  }
  set(inst, Param::US, 0);
  set(inst, Param::LS, 0);
  set(inst, Param::P4, 1);
  set(inst, Param::P3, 1);
  set(inst, Param::OD, 127);
  set(inst, Param::RO, 1);
  set(inst, Param::RotaryOutput, 1);
  set(inst, Param::UpperChannel, 1);
  set(inst, Param::LowerChannel, 2);
  inst.idle();
  drain(inst);
}

// 20 keys per manual, spread over the keyboard (keys 1, 4, ..., 58): upper on channel 1, lower on channel 2.
void holdKeys(vtx3::Instrument& inst) {
  for (int ch = 0; ch < 2; ++ch) {
    for (int i = 0; i < kKeysPerManual; ++i) {
      const int key = 1 + 3 * i;
      const uint8_t msg[3] = {static_cast<uint8_t>(0x90 | ch), static_cast<uint8_t>(35 + key), 100};
      inst.midi(msg, 3, 0);
    }
  }
}

double runOnce(vtx3::Instrument& inst, int64_t samples, std::vector<float>& l, std::vector<float>& r, double& checksum) {
  inst.prepare(kRate, kBlock);
  drain(inst);
  holdKeys(inst);
  const auto t0 = std::chrono::steady_clock::now();
  for (int64_t done = 0; done < samples; done += kBlock) inst.render(l.data(), r.data(), kBlock);
  const auto t1 = std::chrono::steady_clock::now();
  drain(inst);
  checksum = 0.0;
  for (int i = 0; i < kBlock; ++i) checksum += static_cast<double>(l[static_cast<std::size_t>(i)]) * l[static_cast<std::size_t>(i)] +
                                               static_cast<double>(r[static_cast<std::size_t>(i)]) * r[static_cast<std::size_t>(i)];
  return std::chrono::duration<double>(t1 - t0).count();
}

bool parseArg(int& i, int argc, char** argv, const char* name, double& out) {
  if (std::strcmp(argv[i], name) != 0) return false;
  if (i + 1 >= argc) {
    std::fprintf(stderr, "%s needs a value\n", name);
    std::exit(2);
  }
  out = std::atof(argv[++i]);
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  double runs = 5.0, seconds = 10.0, limit = kDefaultLimitPercent;
  for (int i = 1; i < argc; ++i) {
    if (parseArg(i, argc, argv, "--runs", runs) || parseArg(i, argc, argv, "--seconds", seconds) ||
        parseArg(i, argc, argv, "--limit", limit))
      continue;
    std::fprintf(stderr, "usage: vtx3_bench [--runs N] [--seconds S] [--limit PERCENT]\n");
    return 2;
  }
  const int nRuns = std::max(1, static_cast<int>(runs));
  const int64_t blocks = std::max<int64_t>(1, static_cast<int64_t>(seconds * kRate / kBlock));
  const int64_t samples = blocks * kBlock;
  const double audioSeconds = static_cast<double>(samples) / kRate;

  vtx3::Instrument inst(kRate, kBlock);
  configure(inst);
  std::vector<float> l(kBlock), r(kBlock);
  std::vector<double> times;
  double checksum = 0.0;
  for (int k = 0; k < nRuns; ++k) {
    const double t = runOnce(inst, samples, l, r, checksum);
    times.push_back(t);
    std::printf("run %d: %.3f s for %.1f s of audio (%.2f %% of real time)\n", k + 1, t, audioSeconds,
                100.0 * t / audioSeconds);
  }
  std::vector<double> sorted = times;
  std::sort(sorted.begin(), sorted.end());
  const double median = sorted[sorted.size() / 2];
  const double percent = 100.0 * median / audioSeconds;
  const double usPerBlock = 1e6 * median / static_cast<double>(blocks);
  std::printf("VTX-3 benchmark (%s): Dual, %d keys per manual, all drawbars 8, percussion on, OD 127, rotary on, "
              "Stereo, %d Hz, %.1f s, median of %d runs\n",
              kBuild, kKeysPerManual, kRate, audioSeconds, nRuns);
  std::printf("render time: %.2f %% of real time, %.2f us per %d-sample block (limit %.0f %%; last-block energy %.6g)\n",
              percent, usPerBlock, kBlock, limit, checksum);
  if (!(percent < limit)) {
    std::printf("FAIL: %.2f %% >= %.0f %% of real time\n", percent, limit);
    return 1;
  }
  std::printf("PASS\n");
  return 0;
}
