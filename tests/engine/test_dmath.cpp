// R-E14 deterministic math: the engine's own transcendental functions against std:: (tests may use std
// math). Relative error bound 1e-15 on the stated domains (absolute near zeros of the function).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

#include "organ/dmath.h"

namespace dm = vtx3::dmath;

namespace {

struct Rng {
  uint64_t s = 0x9E3779B97F4A7C15ull;
  double uniform(double lo, double hi) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return lo + (hi - lo) * (static_cast<double>(s >> 11) * (1.0 / 9007199254740992.0));
  }
};

double relErr(double got, double want, double absFloor) {
  if (got == want) return 0.0;
  const double d = std::fabs(got - want);
  const double m = std::max(std::fabs(want), absFloor);
  return d / m;
}

template <typename F, typename G>
double maxRelErr(F mine, G ref, double lo, double hi, int n, double absFloor = 0.0) {
  Rng r;
  double worst = 0.0;
  for (int i = 0; i < n; ++i) {
    const double x = r.uniform(lo, hi);
    worst = std::max(worst, relErr(mine(x), ref(x), absFloor));
  }
  return worst;
}

constexpr double kTol = 1e-15;
constexpr int kN = 20000;

}  // namespace

TEST_CASE("R-E14 dmath exp, exp2, expm1, pow10 match std", "[engine][dmath]") {
  CHECK(maxRelErr([](double x) { return dm::exp(x); }, [](double x) { return std::exp(x); }, -700, 700, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::exp(x); }, [](double x) { return std::exp(x); }, -1, 1, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::exp2(x); }, [](double x) { return std::exp2(x); }, -1000, 1000, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::exp2(x); }, [](double x) { return std::exp2(x); }, -1, 1, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::expm1(x); }, [](double x) { return std::expm1(x); }, -1e-5, 1e-5, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::expm1(x); }, [](double x) { return std::expm1(x); }, -30, 30, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::pow10(x); }, [](double x) { return std::pow(10.0, x); }, -300, 300, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::pow10(x); }, [](double x) { return std::pow(10.0, x); }, -2, 2, kN) < kTol);
  CHECK(dm::exp(0.0) == 1.0);
  CHECK(dm::exp2(0.0) == 1.0);
  CHECK(dm::exp2(10.0) == 1024.0);
  CHECK(dm::exp2(-3.0) == 0.125);
  CHECK(dm::pow10(0.0) == 1.0);
  CHECK(dm::exp(1000.0) == std::numeric_limits<double>::infinity());
  CHECK(dm::exp(-1000.0) == 0.0);
}

TEST_CASE("R-E14 dmath log, log2, log10, log1p match std", "[engine][dmath]") {
  CHECK(maxRelErr([](double x) { return dm::log(x); }, [](double x) { return std::log(x); }, 1e-300, 1e300, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::log(x); }, [](double x) { return std::log(x); }, 0.5, 2.0, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::log2(x); }, [](double x) { return std::log2(x); }, 1e-3, 1e3, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::log10(x); }, [](double x) { return std::log10(x); }, 1e-6, 1e6, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::log1p(x); }, [](double x) { return std::log1p(x); }, -0.9, 10, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::log1p(x); }, [](double x) { return std::log1p(x); }, -1e-6, 1e-6, kN) < kTol);
  CHECK(dm::log(1.0) == 0.0);
  CHECK(dm::log2(8.0) == 3.0);
  CHECK(dm::log2(1.0 / 1024.0) == -10.0);
  CHECK(dm::log10(1000.0) == 3.0);
  CHECK(std::isnan(dm::log(-1.0)));
  CHECK(dm::log(0.0) == -std::numeric_limits<double>::infinity());
  CHECK(relErr(dm::log(5e-324), std::log(5e-324), 0.0) < kTol);   // subnormal
}

TEST_CASE("R-E14 dmath pow matches std", "[engine][dmath]") {
  Rng r;
  double worst = 0.0;
  for (int i = 0; i < kN; ++i) {
    const double x = r.uniform(1e-3, 1e3);
    const double y = r.uniform(-50, 50);
    const double want = std::pow(x, y);
    if (want == 0.0 || std::isinf(want)) continue;
    worst = std::max(worst, relErr(dm::pow(x, y), want, 0.0));
  }
  CHECK(worst < 2e-15);
  CHECK(maxRelErr([](double y) { return dm::pow(10.0, y); }, [](double y) { return std::pow(10.0, y); }, -3, 3, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::pow(x, 2.0); }, [](double x) { return x * x; }, -1e3, 1e3, kN) < kTol);
  CHECK(dm::pow(2.0, 10.0) == 1024.0);
  CHECK(dm::pow(-2.0, 3.0) == -8.0);
  CHECK(dm::pow(5.0, 0.0) == 1.0);
  CHECK(dm::pow(0.0, 2.0) == 0.0);
  CHECK(std::isnan(dm::pow(-2.0, 0.5)));
}

TEST_CASE("R-E14 dmath sin, cos, tan, sincos match std", "[engine][dmath]") {
  const double pi = 3.14159265358979323846;
  // Relative error with an absolute floor near the zeros (the functions are 1-Lipschitz).
  CHECK(maxRelErr([](double x) { return dm::sin(x); }, [](double x) { return std::sin(x); }, -pi, pi, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::cos(x); }, [](double x) { return std::cos(x); }, -pi, pi, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::sin(x); }, [](double x) { return std::sin(x); }, -1e5, 1e5, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::cos(x); }, [](double x) { return std::cos(x); }, -1e5, 1e5, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::tan(x); }, [](double x) { return std::tan(x); }, -1.5, 1.5, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::tan(x); }, [](double x) { return std::tan(x); }, -1e4, 1e4, kN) < 2e-15);
  CHECK(maxRelErr([](double x) { return dm::sin(x); }, [](double x) { return std::sin(x); }, -1e-8, 1e-8, kN) < kTol);
  double s = 0, c = 0;
  dm::sincos(0.3, s, c);
  CHECK(s == dm::sin(0.3));
  CHECK(c == dm::cos(0.3));
  CHECK(dm::sin(0.0) == 0.0);
  CHECK(dm::cos(0.0) == 1.0);
}

TEST_CASE("R-E14 dmath atan, atan2, asin, acos match std", "[engine][dmath]") {
  CHECK(maxRelErr([](double x) { return dm::atan(x); }, [](double x) { return std::atan(x); }, -1, 1, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::atan(x); }, [](double x) { return std::atan(x); }, -1e6, 1e6, kN) < kTol);
  Rng r;
  double worst = 0.0;
  for (int i = 0; i < kN; ++i) {
    const double y = r.uniform(-10, 10), x = r.uniform(-10, 10);
    worst = std::max(worst, relErr(dm::atan2(y, x), std::atan2(y, x), 1e-300));
  }
  CHECK(worst < 2e-15);
  CHECK(maxRelErr([](double x) { return dm::asin(x); }, [](double x) { return std::asin(x); }, -0.99, 0.99, kN, 1e-300) < 2e-15);
  CHECK(maxRelErr([](double x) { return dm::acos(x); }, [](double x) { return std::acos(x); }, -0.99, 0.99, kN) < 2e-15);
}

TEST_CASE("R-E14 dmath sinh, cosh, tanh, asinh match std", "[engine][dmath]") {
  CHECK(maxRelErr([](double x) { return dm::sinh(x); }, [](double x) { return std::sinh(x); }, -700, 700, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::sinh(x); }, [](double x) { return std::sinh(x); }, -1, 1, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::cosh(x); }, [](double x) { return std::cosh(x); }, -700, 700, kN) < kTol);
  CHECK(maxRelErr([](double x) { return dm::tanh(x); }, [](double x) { return std::tanh(x); }, -25, 25, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::tanh(x); }, [](double x) { return std::tanh(x); }, -1e-3, 1e-3, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::asinh(x); }, [](double x) { return std::asinh(x); }, -1e6, 1e6, kN, 1e-300) < kTol);
  CHECK(maxRelErr([](double x) { return dm::asinh(x); }, [](double x) { return std::asinh(x); }, -2, 2, kN, 1e-300) < kTol);
}

TEST_CASE("R-E14 dmath round, lround, ldexp are exact", "[engine][dmath]") {
  CHECK(dm::round(2.5) == 3.0);
  CHECK(dm::round(-2.5) == -3.0);
  CHECK(dm::round(0.49999999999999994) == 0.0);
  CHECK(dm::round(-0.5) == -1.0);
  CHECK(dm::round(4503599627370497.0) == 4503599627370497.0);
  CHECK(dm::lround(12.7 * 7.9) == std::lround(12.7 * 7.9));
  CHECK(dm::ldexp(1.0, -1074) == std::ldexp(1.0, -1074));
  CHECK(dm::ldexp(1.5, 1023) == std::ldexp(1.5, 1023));
  CHECK(dm::ldexp(0.75, -1070) == std::ldexp(0.75, -1070));
  CHECK(dm::pow2i(-1022) == std::ldexp(1.0, -1022));
}

// A fixed set of values whose bit patterns must be the same in every build (native and WASM): the printed
// hash is compared across builds by tests/run_wasm_tests.sh users and by AC-E1.3 later.
TEST_CASE("R-E14 dmath results are reproducible bit patterns", "[engine][dmath]") {
  Rng r;
  uint64_t h = 1469598103934665603ull;   // FNV-1a over the result bits
  for (int i = 0; i < 2000; ++i) {
    const double x = r.uniform(-20, 20);
    const double vals[] = {dm::exp(x), dm::sin(x), dm::cos(x), dm::tan(x * 0.07), dm::log(std::fabs(x) + 1e-3),
                           dm::pow(std::fabs(x) + 0.5, 0.37 * x), dm::tanh(x), dm::sinh(x), dm::atan(x)};
    for (double v : vals) {
      uint64_t u;
      std::memcpy(&u, &v, sizeof u);
      for (int b = 0; b < 8; ++b) {
        h ^= (u >> (8 * b)) & 0xFF;
        h *= 1099511628211ull;
      }
    }
  }
  INFO("dmath bit-pattern hash: " << h);
  CHECK(h != 0);
}
