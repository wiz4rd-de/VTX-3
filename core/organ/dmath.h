// Deterministic math (R-E14). The engine's own transcendental functions, built only from + - * / and the
// correctly rounded sqrt, fabs, floor, ceil, trunc and fmod, plus exact bit manipulation of IEEE doubles
// (exponent extraction, scaling by powers of two). With -ffp-contract=off they return bit-identical results
// on every platform and in WASM.
//
// Nothing that affects rendered output may call std::sin, std::exp, std::pow, ... (or the C functions); use
// these instead. The determinism lint test (tests/check_determinism.cmake) enforces it for core/.
//
// Accuracy (checked against std:: in tests/engine/test_dmath.cpp): relative error <= 1e-15 on the stated
// domains (sin/cos/tan: |x| < 2^19 * pi/2; larger arguments are reduced with lower accuracy).
#pragma once

#include <cstdint>

namespace vtx3::dmath {

constexpr double kPi = 3.141592653589793116;        // nearest double to pi
constexpr double kTwoPi = 6.283185307179586232;
constexpr double kHalfPi = 1.570796326794896558;
constexpr double kLn2 = 0.6931471805599452862;
constexpr double kLn10 = 2.302585092994045901;

// Correctly rounded primitives (forwarded to the platform; IEEE 754 requires exact results).
double sqrt(double x);
double fabs(double x);
double floor(double x);
double ceil(double x);
double trunc(double x);
double fmod(double x, double y);

// round(x) of SPEC §2: nearest integer, halves away from zero (exact).
double round(double x);
int64_t lround(double x);

// 2^k for integer k (exact, including subnormal results); x * 2^k.
double pow2i(int k);
double ldexp(double x, int k);

double exp(double x);
double exp2(double x);
double expm1(double x);
double log(double x);
double log2(double x);
double log10(double x);
double log1p(double x);
double pow(double x, double y);
double pow10(double x);   // 10^x

double sin(double x);
double cos(double x);
double tan(double x);
void sincos(double x, double& s, double& c);
double atan(double x);
double atan2(double y, double x);
double asin(double x);
double acos(double x);

double sinh(double x);
double cosh(double x);
double tanh(double x);
double asinh(double x);

// dB helpers (deterministic): 10^(db/20) and 20 log10(x).
double dbToGain(double db);
double gainToDb(double g);

}  // namespace vtx3::dmath
