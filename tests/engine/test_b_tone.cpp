// R-E10 tone control: AC-E10.3 at 96 kHz. Periodic white noise is injected at the tone-control input; the
// transfer function on the bins of one 2^16-sample period (after the 1 s pre-roll) is compared with the
// analytic shelves of R-E10, computed here.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "engine/test_b_common.h"
#include "vtx3/test_access.h"

using namespace vtx3;
using namespace vtx3test;
using test::Point;
using test::TestAccess;

namespace {

double knobDb(int v) { return 12.0 * std::clamp((v - 64) / 63.0, -1.0, 1.0); }

struct ToneResult {
  double maxErrDb = 0.0;   // max |measured - analytic| in dB over 20 Hz .. 16 kHz
  double maxAbsDb = 0.0;   // max |measured| in dB over the same band
};

ToneResult measureTone(int ba, int tr) {
  const double fs = 96000.0;
  auto inst = makeTestInstrument(fs, {{Param::BA, ba}, {Param::TR, tr}});
  TestAccess ta(*inst);
  const double fv = ta.voiceRate();
  const std::size_t period = kFftSize;
  const std::size_t periods = static_cast<std::size_t>(std::ceil(fv / period)) + 1;   // >= 1 s pre-roll + 1
  const std::vector<double> x = b::periodicNoise(0.5, period, periods);
  ta.inject(Point::OverdriveOut, 0, x);
  ta.capture(Point::ToneOut, 0, x.size());
  render(*inst, static_cast<int64_t>(x.size() / 4), 512);
  const std::vector<double>& y = ta.captured(Point::ToneOut, 0);
  REQUIRE(y.size() == x.size());
  const std::vector<b::Cplx> h = b::periodicTransfer(x, y, x.size() - period, period);
  ToneResult r;
  for (std::size_t k = 1; k < h.size(); ++k) {
    const double f = binFrequency(k, fv, period);
    if (f < 20.0) continue;
    if (f > 16000.0) break;
    const double analytic = b::dbOf(b::bassShelf(f, knobDb(ba)) * b::trebleShelf(f, knobDb(tr)));
    const double measured = b::dbOf(h[k]);
    r.maxErrDb = std::max(r.maxErrDb, std::fabs(measured - analytic));
    r.maxAbsDb = std::max(r.maxAbsDb, std::fabs(measured));
  }
  return r;
}

}  // namespace

TEST_CASE("AC-E10.3 tone control at 64 is flat; at 0 and 127 it follows the analytic shelves (96 kHz)",
          "[engine][tone]") {
  // The analytic references of R-E10: half the dB gain at the midpoints, the stated values at 20 Hz / 16 kHz.
  CHECK(std::fabs(b::dbOf(b::bassShelf(250.0, 12.0)) - 6.0) < 1e-9);
  CHECK(std::fabs(b::dbOf(b::trebleShelf(3000.0, 12.0)) - 6.0) < 1e-9);
  CHECK(std::fabs(b::dbOf(b::bassShelf(20.0, 12.0)) - 11.90) < 0.005);
  CHECK(std::fabs(b::dbOf(b::bassShelf(20.0, -12.0)) + 11.90) < 0.005);
  CHECK(std::fabs(b::dbOf(b::trebleShelf(16000.0, 12.0)) - 11.47) < 0.005);
  CHECK(std::fabs(b::dbOf(b::trebleShelf(16000.0, -12.0)) + 11.47) < 0.005);
  CHECK(knobDb(0) == -12.0);
  CHECK(knobDb(127) == 12.0);

  {
    const ToneResult flat = measureTone(64, 64);
    INFO("BA 64 TR 64: max deviation " << flat.maxAbsDb << " dB");
    CHECK(flat.maxAbsDb <= 0.01);
  }
  const int settings[4][2] = {{0, 64}, {127, 64}, {64, 0}, {64, 127}};
  for (const auto& s : settings) {
    const ToneResult r = measureTone(s[0], s[1]);
    INFO("BA " << s[0] << " TR " << s[1] << ": max error vs analytic " << r.maxErrDb << " dB");
    CHECK(r.maxErrDb <= 0.3);
  }
}

TEST_CASE("AC-E10.3 tone control at 64 passes the input bit for bit", "[engine][tone]") {
  auto inst = makeTestInstrument(96000.0);
  TestAccess ta(*inst);
  const std::vector<double> x = whiteNoise(1.0, 40000);
  ta.inject(Point::OverdriveOut, 0, x);
  ta.capture(Point::ToneOut, 0, x.size());
  render(*inst, 10000, 64);
  CHECK(ta.captured(Point::ToneOut, 0) == x);
}
