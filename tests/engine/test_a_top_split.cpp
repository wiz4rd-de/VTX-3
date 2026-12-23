// R-E4a "Top filters": AC-E4.4 (Gentle against the analytic split bands), AC-E4.5 (switching while sounding,
// Original restored), AC-E4.6 (scope: other keys and footages untouched, both manuals alike).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "test_a_reference.h"
#include "vtx3/command.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using atest::kN;
using test::Point;
using test::TestAccess;

namespace {

// The R-E4a table, transcribed here independently of harp_table.h.
struct SplitRef {
  int footage, toneLo, toneHi;
  atest::Flt filter;
  bool star;
  double rIn;
};
constexpr SplitRef kSplit[4] = {{1, 60, 72, atest::Flt::F6, true, 200e3},
                                {1, 73, 79, atest::Flt::F7, true, 200e3},
                                {4, 72, 84, atest::Flt::F7, false, 220e3},
                                {4, 85, 91, atest::Flt::F8p, false, 220e3}};

// Response from the tone (+-1) to the mixer output X at harmonic h.
double analyticGain(int footage, int tone, int h) {
  const SplitRef* b = nullptr;
  for (const SplitRef& s : kSplit)
    if (s.footage == footage && tone >= s.toneLo && tone <= s.toneHi) b = &s;
  REQUIRE(b != nullptr);
  const double hz = h * atest::toneHz(tone);
  return atest::kBusVolts * std::abs(atest::filterResponse(b->filter, b->star, hz)) *
         std::abs(atest::summerResponse(footage, 4, hz)) * atest::kBusRef[footage][4].rIn / b->rIn * atest::kMixGain;
}

std::unique_ptr<Instrument> solo(int footage, int topFilters) {
  return makeTestInstrument(48000.0, {{upperDrawbar(footage), 8}, {Param::TopFilters, topFilters}});
}

bool sameBits(const std::vector<double>& a, const std::vector<double>& b) {
  return a.size() == b.size() && !a.empty() && std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0;
}

double maxStep(const std::vector<double>& x) {
  double m = 0.0;
  for (std::size_t i = 1; i < x.size(); ++i) m = std::max(m, std::fabs(x[i] - x[i - 1]));
  return m;
}

}  // namespace

TEST_CASE("AC-E4.4 Gentle: keys 42..61 of 5 1/3' and 2 2/3' follow the split bands within 0.2 dB", "[engine][topsplit]") {
  for (int footage : {1, 4}) {
    for (int key = 42; key <= 61; ++key) {
      auto inst = solo(footage, 1);
      TestAccess ta(*inst);
      noteOn(*inst, noteOfKey(key));
      render(*inst, 9600, 512);
      const int tone = atest::harpTone(footage, key);
      ta.capture(Point::Tone, tone, kN);   // the reference: the band-limited square droops a little near 20 kHz
      ta.capture(Point::MixerX, 0, kN);
      render(*inst, static_cast<int64_t>(kN / 4), 512);
      const std::vector<double>& x = ta.captured(Point::MixerX, 0);
      const std::vector<double>& t = ta.captured(Point::Tone, tone);
      REQUIRE(x.size() == kN);
      REQUIRE(t.size() == kN);
      for (int h : {1, 3}) {
        const double f = h * atest::toneHz(tone);
        if (f > 16000.0) continue;   // R-E5: the filters match the network up to 16 kHz
        const double gain = std::abs(atest::windowedDft(x, ta.voiceRate(), f, 0, kN)) /
                            std::abs(atest::windowedDft(t, ta.voiceRate(), f, 0, kN));
        const double err = db(gain / analyticGain(footage, tone, h));
        INFO("footage " << footage << " key " << key << " harmonic " << h << ": " << err << " dB");
        CHECK(std::fabs(err) <= 0.2);
      }
    }
  }
}

TEST_CASE("AC-E4.4 Gentle weakens the third harmonic at key 42 by at least 9 dB", "[engine][topsplit]") {
  for (int footage : {1, 4}) {
    double rel[2];
    for (int setting = 0; setting < 2; ++setting) {
      auto inst = solo(footage, setting);
      TestAccess ta(*inst);
      noteOn(*inst, noteOfKey(42));
      render(*inst, 9600, 512);
      ta.capture(Point::MixerX, 0, kN);
      render(*inst, static_cast<int64_t>(kN / 4), 512);
      const std::vector<double>& x = ta.captured(Point::MixerX, 0);
      const double f = atest::toneHz(atest::harpTone(footage, 42));
      rel[setting] = db(std::abs(atest::windowedDft(x, ta.voiceRate(), 3 * f, 0, kN)) /
                        std::abs(atest::windowedDft(x, ta.voiceRate(), f, 0, kN)));
    }
    INFO("footage " << footage << ": third harmonic " << rel[0] << " dB Original, " << rel[1] << " dB Gentle");
    CHECK(rel[0] - rel[1] >= 9.0);
  }
}

TEST_CASE("AC-E4.5 switching while a chord sounds is a 5 ms ramp without a click; Original comes back exactly",
          "[engine][topsplit]") {
  const auto make = [] {
    auto inst = makeTestInstrument(48000.0, {{Param::U2, 8}, {Param::U5, 8}});
    for (int key : {30, 42, 49, 55, 61}) noteOn(*inst, noteOfKey(key));
    return inst;
  };
  constexpr std::size_t kLen = 4 * 14400;   // 300 ms
  auto plain = make();
  auto switched = make();
  TestAccess tp(*plain), ts(*switched);
  for (Instrument* i : {plain.get(), switched.get()}) render(*i, 4800, 64);
  tp.capture(Point::MixerX, 0, kLen);
  ts.capture(Point::MixerX, 0, kLen);
  const int64_t p0 = ts.hostPosition();
  ts.postAt(Command::setParam(Param::TopFilters, 1, Source::Test), p0 + 2400);
  ts.postAt(Command::setParam(Param::TopFilters, 0, Source::Test), p0 + 7200);
  render(*plain, 14400, 64);
  render(*switched, 14400, 64);
  const std::vector<double>& a = tp.captured(Point::MixerX, 0);
  const std::vector<double>& b = ts.captured(Point::MixerX, 0);
  REQUIRE(a.size() == kLen);
  REQUIRE(b.size() == kLen);
  const auto part = [](const std::vector<double>& x, int from, int to) {
    return std::vector<double>(x.begin() + 4 * from, x.begin() + 4 * to);
  };
  CHECK(sameBits(part(a, 0, 2400), part(b, 0, 2400)));
  CHECK_FALSE(sameBits(part(a, 4800, 7200), part(b, 4800, 7200)));
  CHECK(maxStep(b) <= 1.25 * maxStep(a));   // no click
  // Off again: the ramp has ended 5 ms after the next frame boundary and the summer's high-pass has forgotten
  // the difference (tau 2 ms / 1.4 ms) to double precision well before the end.
  double worst = 0.0;
  for (std::size_t i = 4 * 12000; i < kLen; ++i) worst = std::max(worst, std::fabs(a[i] - b[i]));
  CHECK(worst <= 1e-12);
}

TEST_CASE("AC-E4.6 Gentle changes only bus 5 of 5 1/3' and 2 2/3', and both manuals alike", "[engine][topsplit]") {
  constexpr std::size_t kLen = 4 * 4800;
  const auto run = [](int setting, uint64_t keys) {
    auto inst = makeTestInstrument(48000.0, {{Param::Mode, 1}, {Param::TopFilters, setting}});
    TestAccess ta(*inst);
    ta.forceKeys(0, keys, 0);
    ta.forceKeys(1, keys, 0);
    for (int i = 0; i < 18; ++i) ta.capture(Point::POut, i, kLen);
    render(*inst, static_cast<int64_t>(kLen / 4), 64);
    std::vector<std::vector<double>> p;
    for (int i = 0; i < 18; ++i) p.push_back(ta.captured(Point::POut, i));
    return p;
  };
  const auto worst = [](const std::vector<double>& a, const std::vector<double>& b) {
    double w = a.size() == b.size() ? 0.0 : 1.0;
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) w = std::max(w, std::fabs(a[i] - b[i]));
    return w;
  };
  const uint64_t low = (uint64_t{1} << 0) | (uint64_t{1} << 24) | (uint64_t{1} << 40);   // keys 1, 25, 41
  const uint64_t high = (uint64_t{1} << 41) | (uint64_t{1} << 53) | (uint64_t{1} << 54) | (uint64_t{1} << 60);
  const auto lo0 = run(0, low), lo1 = run(1, low), hi0 = run(0, high), hi1 = run(1, high);
  for (int f = 0; f < 9; ++f) {
    INFO("footage " << f);
    CHECK(worst(lo0[f], lo1[f]) <= 1e-15);
    if (f == 1 || f == 4) CHECK(worst(hi0[f], hi1[f]) > 1e-3);
    else CHECK(sameBits(hi0[f], hi1[f]));
    CHECK(sameBits(hi1[f], hi1[9 + f]));
  }
}
