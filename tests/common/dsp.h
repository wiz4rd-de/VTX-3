// Shared measurement helpers for the engine tests (tests may use std:: math; expectations are computed
// independently of the engine code). Everything works identically natively and under WASM.
#pragma once

#include <complex>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vtx3test {

// ---- FFT and spectra ------------------------------------------------------------------------------------
constexpr std::size_t kFftSize = 65536;   // 2^16 (SPEC §13)

// In-place radix-2 complex FFT; data.size() must be a power of two. inverse: e^{+i}, no 1/N scaling.
void fft(std::vector<std::complex<double>>& data, bool inverse = false);

enum class Window { Rectangular, Hann, BlackmanHarris4 };
std::vector<double> window(Window w, std::size_t n);
// Coherent gain (mean of the window).
double coherentGain(const std::vector<double>& w);

// Magnitude spectrum (bins 0..n/2) of x[start .. start+n) with window w, scaled so that a sine of
// amplitude A at a bin centre reads A.
std::vector<double> amplitudeSpectrum(const std::vector<double>& x, std::size_t start, std::size_t n,
                                      Window w = Window::BlackmanHarris4);
double binFrequency(std::size_t bin, double fs, std::size_t n);

// Amplitude of the component at frequency f (Hz): single-frequency DFT over the largest whole number of
// periods of f inside x[start .. start+len). Exact for a stationary signal whose other components are
// harmonics of f.
double amplitudeAt(const std::vector<double>& x, double fs, double f, std::size_t start, std::size_t len);
// Phase (radians, cosine reference at x[start]) of the component at f, same method.
double phaseAt(const std::vector<double>& x, double fs, double f, std::size_t start, std::size_t len);

// ---- levels ---------------------------------------------------------------------------------------------
double db(double ratio);                  // 20 log10
double fromDb(double d);                  // 10^(d/20)
double peak(const std::vector<double>& x, std::size_t start = 0, std::size_t len = SIZE_MAX);
double peakToPeak(const std::vector<double>& x, std::size_t start = 0, std::size_t len = SIZE_MAX);
double rms(const std::vector<double>& x, std::size_t start = 0, std::size_t len = SIZE_MAX);
double mean(const std::vector<double>& x, std::size_t start = 0, std::size_t len = SIZE_MAX);
double centsBetween(double f, double ref);  // 1200 log2(f / ref)

// ---- generators -----------------------------------------------------------------------------------------
std::vector<double> sine(double amplitude, double f, double fs, std::size_t n, double phase = 0.0);
// Deterministic white noise, uniform in [-amplitude, amplitude) (xorshift32 with its own seed).
std::vector<double> whiteNoise(double amplitude, std::size_t n, uint32_t seed = 12345u);
std::vector<double> impulse(double amplitude, std::size_t n, std::size_t at = 0);

// ---- time-domain analysis -------------------------------------------------------------------------------
// Crossing times (fractional sample index, linear interpolation) of `level`; rising: x goes from below to
// at-or-above `level`.
std::vector<double> crossings(const std::vector<double>& x, bool rising, double level = 0.0,
                              std::size_t start = 0, std::size_t len = SIZE_MAX);
// Frequency from the first and last rising zero crossing (whole periods between them).
double frequencyByCrossings(const std::vector<double>& x, double fs, std::size_t start = 0,
                            std::size_t len = SIZE_MAX);
// Mean fraction of each period spent above `level` (whole periods between rising crossings).
double dutyCycle(const std::vector<double>& x, double level = 0.0, std::size_t start = 0, std::size_t len = SIZE_MAX);
// Index of the first sample with |x| > threshold, or -1.
long firstAbove(const std::vector<double>& x, double threshold, std::size_t start = 0);
// Index of the last sample with |x| > threshold, or -1.
long lastAbove(const std::vector<double>& x, double threshold);

// ---- hashing --------------------------------------------------------------------------------------------
// SHA-256 of raw bytes, as lowercase hex (for golden hashes and native/WASM parity checks).
std::string sha256Hex(const void* data, std::size_t len);
// SHA-256 of interleaved little-endian float32 L/R (AC-E1.3 format).
std::string sha256Interleaved(const std::vector<float>& L, const std::vector<float>& R);

}  // namespace vtx3test
