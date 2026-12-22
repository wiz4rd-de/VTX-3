// R-E2 tone generator: AC-E2.1, AC-E2.2, AC-E2.3, AC-E2.4. Expectations are computed here from the SPEC
// values (2 000 240 Hz, the divisor set, equal temperament at A4 = 440 Hz), not from engine code.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

constexpr double kClock = 2000240.0;
constexpr int kN[12] = {451, 426, 402, 379, 358, 338, 319, 301, 284, 268, 253, 239};  // C# .. C
constexpr double kDevCents[12] = {+0.08, -1.19, -0.80, +1.19, -0.12, -0.60, -0.44, +0.11, +0.76, +1.15, +0.87, -0.58};

// Divisor index (0 = C# .. 11 = C) and number of /2 stages of tone t, from SPEC R-E2.
int divisorIndex(int t) { return ((t - 85) % 12 + 12) % 12; }
int stagesOf(int t) { return (85 + divisorIndex(t) - t) / 12; }
double specFrequency(int t, double cents = 0.0) {
  return kClock * std::pow(2.0, cents / 1200.0) / kN[divisorIndex(t)] / std::pow(2.0, stagesOf(t));
}
double etFrequency(int t) { return 440.0 * std::pow(2.0, (24 + t - 69) / 12.0); }

// Renders `seconds` with every tone captured; returns the instrument (captures stay readable).
std::unique_ptr<Instrument> captureTones(double fs, double seconds, std::initializer_list<int> tones) {
  auto inst = makeTestInstrument(fs);
  TestAccess ta(*inst);
  const std::size_t n = static_cast<std::size_t>(seconds * fs * 4.0);
  for (int t : tones) ta.capture(Point::Tone, t, n);
  render(*inst, static_cast<int64_t>(seconds * fs), 256);
  return inst;
}

}  // namespace

TEST_CASE("AC-E2.1 top-octave frequencies at tune 64", "[engine][tonegen]") {
  auto inst = captureTones(48000.0, 1.0, {85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  for (int i = 0; i < 12; ++i) {
    const int t = 85 + i;
    const double f = frequencyByCrossings(ta.captured(Point::Tone, t), fv);
    INFO("tone " << t << " measured " << f << " Hz");
    CHECK(std::fabs(centsBetween(f, kClock / kN[i])) <= 0.01);          // 2 000 240 / N +- 0.01 cent
    CHECK(std::fabs(centsBetween(f, etFrequency(t))) <= 2.0);           // within +-2 cents of ET (R)
    CHECK(std::fabs(centsBetween(f, etFrequency(t)) - kDevCents[i]) <= 0.02);  // the (C) deviation list
  }
  // The ET range of the top octave: C#8 4434.92 Hz ... C9 8372.02 Hz.
  CHECK(std::fabs(etFrequency(85) - 4434.92) < 0.01);
  CHECK(std::fabs(etFrequency(96) - 8372.02) < 0.01);
}

TEST_CASE("AC-E2.2 divider chains: exact octaves, 50 % duty, coincident edges", "[engine][tonegen]") {
  const double fs = 48000.0;
  auto inst = makeTestInstrument(fs);
  TestAccess ta(*inst);
  const std::size_t n = static_cast<std::size_t>(2.0 * fs * 4.0);   // 2 s: several periods of tone 0
  ta.captureAll(Point::Tone, n);
  render(*inst, static_cast<int64_t>(2.0 * fs), 256);
  const double fv = ta.voiceRate();

  // No tone above tone 96 exists.
  CHECK(test::pointInfo(Point::Tone).count == 97);
  ta.capture(Point::Tone, 97, 16);
  CHECK(ta.captured(Point::Tone, 97).empty());

  const double f96 = frequencyByCrossings(ta.captured(Point::Tone, 96), fv);
  std::vector<int> tones = {0, 12, 24, 48, 84};
  for (int t = 1; t <= 11; ++t) tones.push_back(t);
  for (int t : tones) {
    const std::vector<double>& x = ta.captured(Point::Tone, t);
    const int top = 85 + divisorIndex(t);
    const int k = stagesOf(t);
    const double ft = frequencyByCrossings(x, fv);
    const double ftop = frequencyByCrossings(ta.captured(Point::Tone, top), fv);
    INFO("tone " << t << " = tone " << top << " / 2^" << k << ": " << ft << " Hz");
    // Tone t - 12k = tone t / 2^k: equal to the measurement precision (1e-6 relative = 0.002 cent).
    CHECK(std::fabs(ft * std::pow(2.0, k) / ftop - 1.0) < 1e-6);
    CHECK(std::fabs(centsBetween(ft, specFrequency(t))) <= 0.01);
    // Every divided tone has 50 % duty +- 0.1 %.
    const double duty = dutyCycle(x);
    CHECK(duty >= 0.499);
    CHECK(duty <= 0.501);
  }
  // Tone 0 = 32.69 Hz.
  CHECK(std::fabs(frequencyByCrossings(ta.captured(Point::Tone, 0), fv) - 32.69) < 0.005);
  CHECK(std::fabs(f96 / frequencyByCrossings(ta.captured(Point::Tone, 0), fv) / 256.0 - 1.0) < 1e-6);

  // Each edge of tone t - 12 coincides with a falling edge of tone t within one voice-path sample, for
  // every divider stage of every chain.
  for (int t = 12; t <= 96; ++t) {
    const std::vector<double> parentFalls = crossings(ta.captured(Point::Tone, t), false);
    const std::vector<double>& child = ta.captured(Point::Tone, t - 12);
    std::vector<double> childEdges = crossings(child, true);
    const std::vector<double> cf = crossings(child, false);
    childEdges.insert(childEdges.end(), cf.begin(), cf.end());
    REQUIRE(!childEdges.empty());
    double worst = 0.0;
    for (double e : childEdges) {
      auto it = std::lower_bound(parentFalls.begin(), parentFalls.end(), e);
      double d = 1e9;
      if (it != parentFalls.end()) d = std::min(d, std::fabs(*it - e));
      if (it != parentFalls.begin()) d = std::min(d, std::fabs(*(it - 1) - e));
      worst = std::max(worst, d);
    }
    INFO("tone " << t - 12 << " vs falling edges of tone " << t);
    CHECK(worst <= 1.0);
  }
}

TEST_CASE("AC-E2.3 tune 0, 64, 127 on tone 57 with continuous phase", "[engine][tonegen]") {
  const double fs = 48000.0;
  for (int tune : {0, 127}) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const int64_t pre = static_cast<int64_t>(fs);      // 1 s at tune 64
    const int64_t post = static_cast<int64_t>(fs);     // 1 s at the new tune
    ta.capture(Point::Tone, 57, static_cast<std::size_t>((pre + post) * 4));
    render(*inst, pre, 64);
    inst->post(Command::setParam(Param::Tune, tune));
    render(*inst, post, 64);
    const std::vector<double>& x = ta.captured(Point::Tone, 57);
    const double fv = ta.voiceRate();
    // The change takes effect at the first frame boundary at or after `pre`.
    int64_t j = 0;
    while (ta.frameBoundary(j) < pre) ++j;
    const std::size_t change = static_cast<std::size_t>(4 * ta.frameBoundary(j));

    const double f64 = frequencyByCrossings(x, fv, 0, change - 8);
    const double fNew = frequencyByCrossings(x, fv, change + 64, x.size() - change - 64);
    const double cents = centsBetween(fNew, f64);
    const double want = (tune - 64) * 50.0 / 64.0;     // -50.0 / +49.21875
    INFO("tune " << tune << ": " << cents << " cents");
    CHECK(std::fabs(cents - want) <= 0.05);
    CHECK(std::fabs(centsBetween(f64, specFrequency(57))) <= 0.01);

    // Phase continuity: the half period that spans the change is completed at the new rate from the phase
    // reached at the old rate: (tc - ta)/P_old + (tb - tc)/P_new = 1/2.
    std::vector<double> edges = crossings(x, true);
    const std::vector<double> falls = crossings(x, false);
    edges.insert(edges.end(), falls.begin(), falls.end());
    std::sort(edges.begin(), edges.end());
    auto it = std::lower_bound(edges.begin(), edges.end(), static_cast<double>(change));
    REQUIRE(it != edges.begin());
    REQUIRE(it != edges.end());
    const double tb = *it, tA = *(it - 1), tc = static_cast<double>(change);
    const double halfCycles = (tc - tA) * f64 / fv + (tb - tc) * fNew / fv;
    CHECK(std::fabs(halfCycles - 0.5) < 0.005);
  }
}

TEST_CASE("AC-E2.4 tones 36 and 96 alias components <= -70 dB", "[engine][tonegen]") {
  for (double fs : {48000.0, 44100.0}) {
    auto inst = makeTestInstrument(fs);
    TestAccess ta(*inst);
    const std::size_t pre = static_cast<std::size_t>(fs * 4.0);   // 1 s pre-roll at the voice rate
    ta.capture(Point::Tone, 36, pre + kFftSize);
    ta.capture(Point::Tone, 96, pre + kFftSize);
    render(*inst, static_cast<int64_t>((pre + kFftSize) / 4 + 1), 256);
    const double fv = ta.voiceRate();
    for (int t : {36, 96}) {
      const std::vector<double> spec = amplitudeSpectrum(ta.captured(Point::Tone, t), pre, kFftSize);
      const double f0 = specFrequency(t);
      // Reference: the fundamental measured exactly (whole periods): a square wave's 4/pi, less the small
      // in-band droop of the band-limiting (at most 0.13 dB for tone 96 at 44.1 kHz).
      const double fund = amplitudeAt(ta.captured(Point::Tone, t), fv, f0, pre, kFftSize);
      CHECK(std::fabs(db(fund / (4.0 / 3.14159265358979323846))) < 0.2);
      double worst = 0.0;
      double worstF = 0.0;
      const std::size_t lo = static_cast<std::size_t>(std::ceil(20.0 * kFftSize / fv));
      const std::size_t hi = static_cast<std::size_t>(std::floor(20000.0 * kFftSize / fv));
      for (std::size_t b = lo; b <= hi; ++b) {
        const double f = binFrequency(b, fv, kFftSize);
        const double h = f / f0;
        const double nearest = std::round(h);
        if (nearest >= 1.0 && std::fabs(h - nearest) * f0 * kFftSize / fv <= 8.0) continue;   // a harmonic
        if (spec[b] > worst) {
          worst = spec[b];
          worstF = f;
        }
      }
      // The window's scalloping (<= 0.83 dB for Blackman-Harris) can only lower a component's reading, so
      // the limit is checked with that margin.
      INFO("fs " << fs << " tone " << t << ": worst non-harmonic component " << db(worst / fund) << " dB at "
                 << worstF << " Hz");
      CHECK(db(worst / fund) <= -70.0 - 0.83);
    }
  }
}

// R-E14 for the tone generator (complete in slice S1): every tone, with a tune change at a frame boundary,
// hashed as raw doubles. The hash is the same natively and under WASM (and must be on every OS).
TEST_CASE("R-E14 tone generator output is bit-identical across builds (golden hash)", "[engine][tonegen]") {
  auto inst = makeTestInstrument(48000.0);
  TestAccess ta(*inst);
  const std::size_t n = 4 * 3000;
  ta.captureAll(Point::Tone, n);
  render(*inst, 1000, 64);
  inst->post(Command::setParam(Param::Tune, 101));
  render(*inst, 2000, 64);
  std::vector<double> all;
  for (int t = 0; t < 97; ++t) {
    const std::vector<double>& c = ta.captured(Point::Tone, t);
    REQUIRE(c.size() == n);
    all.insert(all.end(), c.begin(), c.end());
  }
  const std::string h = sha256Hex(all.data(), all.size() * sizeof(double));
  INFO("tone hash " << h);
  CHECK(h == "9ea09980dbe7093bc653137e60219871b07152b7ef67ab2329218b069c9c0a33");
}
