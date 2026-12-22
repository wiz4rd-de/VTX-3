// Shared instrument helpers for the core tests: the SPEC §13 test registration, MIDI helpers, rendering
// with arbitrary block sizes, captures. Use these in every engine and panel test.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "vtx3/instrument.h"
#include "vtx3/params.h"
#include "vtx3/test_access.h"

namespace vtx3test {

using vtx3::Param;
using ParamValue = std::pair<vtx3::Param, int>;

// The SPEC §13 "test registration": Single, all drawbars 0, selectors DRAWBAR, percussion switches off,
// PV 127, PD 64, KC 0, OD 0, BA 64, TR 64, rotary off, volume 127, expression 127, tune 64, default trims,
// Mono. `overrides` are applied on top (in order).
std::vector<ParamValue> testRegistration(std::initializer_list<ParamValue> overrides = {});

// Constructs an instrument at `fs`, applies the test registration plus overrides via SetParam commands
// (source Test) and idle(), then calls prepare(fs, maxBlock) so no ramp is running (SPEC §13). The event
// queue is drained.
std::unique_ptr<vtx3::Instrument> makeTestInstrument(double fs = 48000.0,
                                                     std::initializer_list<ParamValue> overrides = {},
                                                     int maxBlock = 512);

// Applies params now through commands + idle() (only valid before the first render after prepare()).
void applyParamsIdle(vtx3::Instrument& inst, const std::vector<ParamValue>& params);

void drainEvents(vtx3::Instrument& inst);

// Raw MIDI to the next render() block, at `offset` samples into it. channel 1..16.
void noteOn(vtx3::Instrument& inst, int note, int offset = 0, int channel = 1, int velocity = 100);
void noteOff(vtx3::Instrument& inst, int note, int offset = 0, int channel = 1);
void controlChange(vtx3::Instrument& inst, int cc, int value, int offset = 0, int channel = 1);
void programChange(vtx3::Instrument& inst, int program, int offset = 0, int channel = 1);
// Key k (1..61) is MIDI note 35 + k.
constexpr int noteOfKey(int key) { return 35 + key; }

struct Stereo {
  std::vector<float> L, R;
};

// Renders n host samples in blocks of `block`.
Stereo render(vtx3::Instrument& inst, int64_t n, int block = 64);

// A MIDI message at an absolute host-sample position.
struct TimedMidi {
  int64_t pos;
  std::vector<uint8_t> bytes;
};
// A command at an absolute host-sample position (posted through TestAccess::postAt).
struct TimedCommand {
  int64_t pos;
  vtx3::Command cmd;
};
// Renders `total` samples with block size `block` (0: renders nothing and returns empty buffers), feeding
// every event to the block that contains its position (as a host does). Events must be sorted by pos.
Stereo renderStream(vtx3::Instrument& inst, const std::vector<TimedMidi>& midi, int64_t total, int block,
                    const std::vector<TimedCommand>& commands = {});

// Embedded test data (tests/golden/*.txt, see CMakeLists): returns the text of golden file `stem`.
std::string_view goldenText(std::string_view stem);

}  // namespace vtx3test
