// R-E14 guards for the S8 speed-ups: the inlined / lane-batched code paths must give exactly the bits of the
// plain scalar definitions they replace (on every build: vector extensions or not). The pinned hashes
// (AC-E1.3 goldens, Engine A/B hashes) cover the filters, summers, buses and tone generator; these tests
// cover the overdrive solver's own pieces (inline expm1 and asinh, the lane-batched stage) over wide input
// ranges.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "common/dsp.h"
#include "common/harness.h"
#include "organ/dmath.h"
#include "organ/dmath_kernels.h"
#include "organ/overdrive.h"
#include "vcx3/test_access.h"

using namespace vcx3;
using namespace vcx3test;
using test::Point;
using test::TestAccess;

namespace {

uint64_t bitsOf(double x) {
  uint64_t u;
  std::memcpy(&u, &x, sizeof u);
  return u;
}

}  // namespace

TEST_CASE("R-E14 dmath inline expm1 kernel equals dmath::expm1 bit for bit for 0 <= x <= 40", "[engine][dmath][s8]") {
  std::vector<double> xs = {0.0, 0x1p-1074, 0x1p-60, 0x1p-55, 0x1p-54, 0x1.0000000000001p-54, 1e-12, 1e-6,
                            0.3465, std::nextafter(0.3465, 1.0), std::nextafter(0.3465, 0.0), 0.5, 1.0, 40.0};
  // Every halfway point of the reduction (x / ln 2 = k + 0.5) and its neighbours.
  for (int k = 0; k <= 58; ++k) {
    const double x = (k + 0.5) * 0.6931471805599453;
    xs.push_back(x);
    xs.push_back(std::nextafter(x, 0.0));
    xs.push_back(std::nextafter(x, 100.0));
  }
  uint32_t r = 0x12345678u;
  for (int i = 0; i < 200000; ++i) {
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    xs.push_back(40.0 * static_cast<double>(r) / 4294967296.0);
    xs.push_back(std::ldexp(static_cast<double>(r) / 4294967296.0, -static_cast<int>(r % 60u)));
  }
  int mismatches = 0;
  for (double x : xs) {
    if (x > 40.0) continue;
    if (bitsOf(dmath::kernel::expm1Small(x)) != bitsOf(dmath::expm1(x))) ++mismatches;
  }
  CHECK(mismatches == 0);
}

TEST_CASE("R-E14 dmath inline asinh kernel equals dmath::asinh bit for bit for 2 < z <= 2^28", "[engine][dmath][s8]") {
  std::vector<double> zs = {std::nextafter(2.0, 3.0), 2.5, 3.0, 1e3, 1e6, 0x1p28, std::nextafter(0x1p28, 0.0)};
  uint32_t r = 0x9E3779B9u;
  for (int i = 0; i < 200000; ++i) {
    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    // log-uniform over (2, 2^28]
    zs.push_back(2.0 * std::exp2(27.0 * static_cast<double>(r) / 4294967296.0));
  }
  int mismatches = 0;
  for (double z : zs) {
    if (!(z > 2.0 && z <= 0x1p28)) continue;
    if (bitsOf(dmath::kernel::asinhLarge(z)) != bitsOf(dmath::asinh(z))) ++mismatches;
  }
  CHECK(mismatches == 0);
}

TEST_CASE("R-E14 the lane-batched overdrive stage equals its scalar transfer curve bit for bit", "[engine][overdrive][s8]") {
  // Inputs: a dense sweep over +-8 V, tiny and exact-zero values, both signs, in an order that mixes
  // converging speeds inside one batch of lanes.
  std::vector<double> x;
  for (int i = -4000; i <= 4000; ++i) x.push_back(i * 0.002);
  for (int e = -300; e <= 1; e += 7) {
    x.push_back(std::ldexp(1.0, e));
    x.push_back(-std::ldexp(1.37, e));
    x.push_back(0.0);
  }
  const std::vector<double> noise = whiteNoise(6.0, 20000, 99u);
  x.insert(x.end(), noise.begin(), noise.end());
  for (int od : {0, 1, 40, 64, 100, 126, 127}) {
    auto inst = makeTestInstrument(48000.0, {{Param::OD, od}});
    TestAccess ta(*inst);
    ta.inject(Point::MixerX, 0, x);
    ta.capture(Point::OverdriveOut, 0, x.size());
    render(*inst, static_cast<int64_t>(x.size() / 4 + 64), 61);
    const std::vector<double>& y = ta.captured(Point::OverdriveOut, 0);
    REQUIRE(y.size() == x.size());
    const double rp = ta.value(Point::OverdriveRp);
    int mismatches = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
      if (bitsOf(y[i]) != bitsOf(organ::Overdrive::transfer(x[i], rp))) ++mismatches;
    INFO("OD " << od);
    CHECK(mismatches == 0);
  }
}
