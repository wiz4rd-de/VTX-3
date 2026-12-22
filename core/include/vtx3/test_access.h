// Test-only interface (§9.4 last bullet). The Point enum exists in every build (it costs nothing); the
// TestAccess class and the capture/injection machinery exist only when the core is compiled with
// VTX3_TEST_BUILD=1 (target vtx3_core_test). All allocation happens in the arming calls; render() never
// allocates: a capture stops recording when its capacity is reached.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "vtx3/command.h"
#include "vtx3/instrument.h"

namespace vtx3::test {

// Probe points. "voice" points run at 4 f_s, "host" points at f_s. Index ranges are given per point;
// manual 0 = upper, 1 = lower; footage f = 0..8 in panel order (16' ... 1'); bus b = 0..4 (bus number - 1).
enum class Point : uint8_t {
  // --- signals between stages (capture; [inject] = injection replaces the signal) ---
  Tone,            // voice, idx = tone t 0..96 (R-E2)
  Bus,             // voice, idx = manual*45 + f*5 + b (R-E4)                                  [inject]
  FilterOut,       // voice, idx = manual*45 + f*5 + b (R-E5)                                  [inject]
  POut,            // voice, idx = manual*9 + f (R-E6 (P) output)
  ManualOut,       // voice, idx = manual (M of R-E7)
  Perc,            // voice, PERC term (R-E8)
  Click,           // voice, CLICK term (R-E9)
  MixerX,          // voice, mixer output X = overdrive input (R-E7)                           [inject]
  OverdriveOut,    // voice, overdrive output = tone-control input (R-E10)                    [inject]
  ToneOut,         // voice, tone-control output = decimator input (R-E10)
  RotaryIn,        // host, decimator output = rotary input (R-E11)                            [inject]
  WetLow,          // host, idx = channel 0 L path / 1 R path (R-E11)
  WetHigh,         // host, idx = channel
  RotaryOut,       // host, idx = channel: `out`, the volume input (R-E11)
  OutputNode,      // host, idx = channel: output node in volts (R-E12)
  // --- smoothed values and states (capture as per-sample traces; read with value()) ---
  DrawbarGain,     // voice, idx = manual*9 + f (R-E7 g(p), smoothed)
  SelectorGate,    // voice, idx = manual*4 + selector 0 DRAWBAR, 1 I, 2 II, 3 III (R-E7)
  PercVolumeGain,  // voice, PV/127 smoothed (R-E8)
  PercEnvelope,    // voice, e (R-E8)
  ClickGain,       // voice, KC/127 smoothed (R-E9)
  ClickGate,       // voice, 1 while the click gate is open, else 0 (R-E9)
  BassDb,          // voice, bass shelf gain in dB, smoothed (R-E10)
  TrebleDb,        // voice, treble shelf gain in dB, smoothed (R-E10)
  OverdriveRp,     // voice, pot resistance R_p in ohms, smoothed (R-E10)
  VolumeGain,      // host, volume/127 smoothed (R-E12)
  ExpressionGain,  // host, expression/127 smoothed (before squaring, R-E12)
  RotaryMix,       // host, r of ROTARY ON (R-E11)
  RotorRate,       // host, idx = rotor 0 low / 1 high: v in Hz (R-E11)
  RotorPhase,      // host, idx = rotor: phi in [0, 1)
  BbdDelay,        // host, idx = rotor*2 + channel: delay in seconds (R-E11)
  Count
};

constexpr int kNumPoints = static_cast<int>(Point::Count);

struct PointInfo {
  Point point;
  const char* name;
  int count;        // number of indices
  bool voiceRate;   // true: 4 f_s, false: f_s
  bool injectable;
};

const PointInfo& pointInfo(Point p);

#if VTX3_TEST_BUILD

class TestAccess {
public:
  explicit TestAccess(Instrument& instrument);

  // --- capture: arm before rendering (allocates `capacity` samples now). Recording starts with the next
  // rendered sample of that point and stops at capacity. Re-arming clears the previous data.
  void capture(Point p, int idx, std::size_t capacity);
  void captureAll(Point p, std::size_t capacity);              // every index of p
  const std::vector<double>& captured(Point p, int idx) const;
  void clearCaptures();

  // --- injection (injectable points only): from the next rendered sample of that point on, the signal is
  // replaced by `samples` (at the point's rate); after the last sample it is replaced by 0 until cleared.
  void inject(Point p, int idx, std::vector<double> samples);
  void clearInjections();

  // --- instantaneous values: the current value of a state point (stage getter), or the last processed
  // sample of a signal point.
  double value(Point p, int idx = 0) const;

  // --- timing and keys
  int64_t hostPosition() const;                 // absolute host sample of the next render()
  int64_t framesApplied() const;                // number of frame boundaries processed so far
  int64_t frameBoundary(int64_t j) const;       // B_j of R-E1 for the prepared rate
  int hostRate() const;                         // f_s (integer Hz)
  int voiceRate() const;                        // 4 f_s
  bool keyLatched(int manual, int key) const;   // key 1..61, the latched state of the current frame
  bool keyDown(int manual, int key) const;      // held by at least one source (not yet latched)
  int64_t anyKeyTriggers() const;               // percussion triggers fired since prepare() (R-E3)
  int64_t keyDownTriggers() const;              // click triggers fired since prepare() (R-E3)
  int64_t lastAnyKeyTriggerFrame() const;       // -1 if none
  int64_t lastKeyDownTriggerFrame() const;      // -1 if none

  // From frame boundary j on, the latched key states of `manual` are `keys` (bit k-1 = key k), ignoring
  // the sources, until releaseForcedKeys(). j must not be in the past.
  void forceKeys(int manual, uint64_t keys, int64_t frame);
  void releaseForcedKeys(int manual, int64_t frame);

  // Enters a command stamped with an explicit absolute host-sample position (call between renders, from
  // the rendering thread). It takes effect at the first frame boundary at or after `position`.
  bool postAt(const Command& c, int64_t position);

  // Renders n host samples into internal scratch (outputs discarded); convenience for long pre-rolls.
  void renderDiscard(int64_t n, int block = 512);

  // AC-E14.1: calls f(name, value) for every floating-point state value of the engine: every stage's
  // recursive states, smoothers, coefficients, delay lines and decimator history (both manuals, rendered or
  // not) and the signal buffers between the stages. `name` names the stage and field.
  void forEachState(const std::function<void(const char* name, double value)>& f) const;

private:
  Instrument& inst_;
};

#endif  // VTX3_TEST_BUILD

}  // namespace vtx3::test
