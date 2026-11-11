// Engine A test references: the SPEC §7 component values of R-E2, R-E4, R-E5 and R-E6 transcribed here
// independently of core/organ (harp_table.h, constants.h), the "analytic response" of the networks computed
// from them with complex arithmetic (SPEC §13 preamble), and measurement helpers shared by the test_a_*
// files. Nothing here calls engine code.
#pragma once

#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "vcx3/instrument.h"

namespace atest {

constexpr double kPi = 3.14159265358979323846;
constexpr double kBusVolts = 0.25;        // R-E4 A_S
constexpr double kMixGain = 0.33;         // R-E7 33 kOhm / 100 kOhm
constexpr std::size_t kN = 65536;         // §13: 2^16-point FFT

// R-E4 table, per footage (panel order) and bus 1..5: tones, fixed filter, starred (R2 = 270 kOhm), R_in.
enum class Flt { F1, F2, F3, F4, F5, F6, F7, F8, F8p, F9, F10 };
struct BusRef {
  int toneLo, toneHi;
  Flt filter;
  bool star;
  double rIn;
};
extern const BusRef kBusRef[9][5];

// R-E6: R_f, C_c and the high-pass corner (C) per footage.
struct SummerRef {
  double rf, cc, cornerHz;
};
extern const SummerRef kSummerRef[9];

// R-E4 offsets o per footage (t = k + 11 + o; if t > 96 then t - 12).
int harpTone(int footage, int key);
// Bus (0..4) of key k on footage f per the R-E4 ranges (1' buses 4/5 told apart by key).
int harpBus(int footage, int key);

// R-E2 at tune 64: f_clk / N / 2^m for tone t.
double toneHz(int tone);

// Analytic R-E5 response of the fixed filter of (footage, bus) at frequency hz: the node equations of the
// filter A network (39k, C1, R1, R2, C2, C3, unity follower) solved at s = j 2 pi f, or the F8 one pole.
std::complex<double> filterResponse(int footage, int bus, double hz);
std::complex<double> filterResponse(Flt filter, bool star, double hz);
// Analytic R-E6 response from the fixed-filter output of (footage, bus) to the (P) output:
// -R_f / R_in,b x s / (s + G / C_c).
std::complex<double> summerResponse(int footage, int bus, double hz);

// Blackman-Harris (4-term) windowed DFT of x[start .. start+n) at frequency f, scaled so that a sine of
// amplitude A reads |A| (phase: cosine reference at x[start]).
std::complex<double> windowedDft(const std::vector<double>& x, double fs, double f, std::size_t start,
                                 std::size_t n);

// Renders until the instrument's host position is the next (not yet applied) frame boundary.
void alignToFrame(vcx3::Instrument& inst);

// Number of 0 -> 1 transitions in a gate trace (a trace starting at 1 counts one).
int risingEdges(const std::vector<double>& gate);

}  // namespace atest
