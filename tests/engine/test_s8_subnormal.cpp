// AC-E14.1 (native only): after a chord, 60 s of silence at 44.1, 48 and 96 kHz leave no subnormal in any
// state variable. TestAccess::forEachState visits every floating-point state value of every stage (filters,
// summers, smoothers, envelope, shelves, rotary filters and delay lines, decimator history, ...) and the
// signal buffers between the stages; the scan runs once per second of silence. The engine output samples are
// checked too (a subnormal float would cost hosts time and could be flushed differently).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "common/harness.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

struct Scan {
  int64_t values = 0;
  int64_t subnormal = 0;
  int64_t nonFinite = 0;
  std::string first;   // name of the first offending value
};

Scan scanState(const TestAccess& ta) {
  Scan s;
  ta.forEachState([&](const char* name, double v) {
    ++s.values;
    const int c = std::fpclassify(v);
    if (c == FP_SUBNORMAL) ++s.subnormal;
    if (c == FP_NAN || c == FP_INFINITE) ++s.nonFinite;
    if ((c == FP_SUBNORMAL || c == FP_NAN || c == FP_INFINITE) && s.first.empty()) s.first = name;
  });
  return s;
}

int64_t subnormalFloats(const Stereo& s) {
  int64_t n = 0;
  for (const std::vector<float>* ch : {&s.L, &s.R})
    for (float v : *ch) n += std::fpclassify(v) == FP_SUBNORMAL ? 1 : 0;
  return n;
}

struct Scenario {
  const char* name;
  std::vector<ParamValue> params;
  bool dual;
};

std::vector<Scenario> scenarios() {
  return {
      // Everything recursive in use: Dual, percussion, click, overdrive, both shelves off centre (treble
      // ramps back to its bypass in the silence), rotary on FAST in Stereo.
      {"full", {{Param::Mode, 1}, {Param::U1, 8}, {Param::U2, 6}, {Param::U3, 8}, {Param::U4, 5}, {Param::U5, 4},
                {Param::U6, 3}, {Param::U7, 2}, {Param::U8, 2}, {Param::U9, 1}, {Param::L2, 4}, {Param::L3, 8},
                {Param::L4, 8}, {Param::L5, 3}, {Param::P4, 1}, {Param::P3, 1}, {Param::PD, 30}, {Param::KC, 127},
                {Param::OD, 60}, {Param::BA, 90}, {Param::TR, 40}, {Param::RO, 1}, {Param::RF, 1},
                {Param::RotaryOutput, 1}, {Param::TopFilters, 1}},
       true},
      // The bypass paths: Single, tone flat, OD 0, rotary off.
      {"plain", {{Param::U3, 8}, {Param::U4, 8}, {Param::U9, 4}, {Param::P4, 1}, {Param::KC, 60}}, false},
  };
}

}  // namespace

TEST_CASE("AC-E14.1 60 s of silence after a chord leaves no subnormal in any state variable (44.1/48/96 kHz)",
          "[engine][realtime][native]") {
  for (const Scenario& sc : scenarios()) {
    for (double fs : {44100.0, 48000.0, 96000.0}) {
      auto inst = makeTestInstrument(fs);
      applyParamsIdle(*inst, sc.params);
      inst->prepare(fs, 512);
      drainEvents(*inst);
      TestAccess ta(*inst);
      const int second = static_cast<int>(fs);
      for (int k : {13, 25, 29, 32, 37, 44}) noteOn(*inst, noteOfKey(k), 0, 1);
      if (sc.dual)
        for (int k : {20, 27}) noteOn(*inst, noteOfKey(k), 0, 2);
      render(*inst, second, 512);
      for (int k : {13, 25, 29, 32, 37, 44}) noteOff(*inst, noteOfKey(k), 0, 1);
      if (sc.dual)
        for (int k : {20, 27}) noteOff(*inst, noteOfKey(k), 0, 2);
      int64_t worstSubnormal = 0, nonFinite = 0, floatSubnormal = 0, values = 0;
      std::string first;
      for (int s = 0; s < 60; ++s) {
        const Stereo out = render(*inst, second, 512);
        floatSubnormal += subnormalFloats(out);
        const Scan scan = scanState(ta);
        values = scan.values;
        if (scan.subnormal > worstSubnormal) worstSubnormal = scan.subnormal;
        nonFinite += scan.nonFinite;
        if (first.empty()) first = scan.first;
      }
      INFO(sc.name << " at " << fs << " Hz: " << values << " state values per scan, first offending value: "
                   << (first.empty() ? "none" : first));
      CHECK(values > 40000);   // every stage visited (about 43 000 values)
      CHECK(worstSubnormal == 0);
      CHECK(nonFinite == 0);
      CHECK(floatSubnormal == 0);
    }
  }
}

TEST_CASE("AC-E14.1 the state scan finds a subnormal that reaches the signal path (check of the check)",
          "[engine][realtime][native]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  render(*inst, 4800, 512);
  CHECK(scanState(ta).subnormal == 0);
  ta.inject(Point::MixerX, 0, std::vector<double>(4 * 4800, 1e-310));
  render(*inst, 1000, 512);
  const Scan scan = scanState(ta);
  INFO("first subnormal: " << scan.first);
  CHECK(scan.subnormal > 0);
}
