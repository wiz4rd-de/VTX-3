// AC-S1.1 (R-S1) shared definition, header-only so that other test binaries can include it.
//
// HOST-PATH HOOK for slice S10 (plugin): the plugin-side native test "AC-S1.1 host path" (with the real
// AudioProcessor) includes this header, starts a processor in the first-run state, writes every
// acs11::randomFields() value through the processor's host parameter of the same index (§4.6 order =
// Param order), processes a few blocks, and then requires
//   - the instance's saved state == acs11::expectedBlob() byte for byte (identical core state), and
//   - exactly acs11::expectedEvents(param) ParamChanged events per field (one per actual change).
// The core part of the same path (Source::Host commands entered with Instrument::postFromAudio, as the
// processor does) is checked in tests/panel/test_p_sync.cpp.
#pragma once

#include <memory>
#include <random>
#include <vector>

#include "vtx3/params.h"
#include "vtx3/state.h"
#include "vtx3/state_codec.h"

namespace vtx3test::acs11 {

struct Field {
  vtx3::Param param;
  int value;
};

// Every registration field (§4.1 order) at a random in-range value; std::mt19937 seeded with 1 (its output
// sequence is fixed by the C++ standard, so every platform and WASM draw the same values).
inline std::vector<Field> randomFields() {
  std::mt19937 rng(1);
  std::vector<Field> f;
  for (int i = 0; i < vtx3::kNumRegistrationFields; ++i) {
    const vtx3::ParamInfo& info = vtx3::paramInfo(vtx3::paramAt(i));
    const uint32_t span = static_cast<uint32_t>(info.max - info.min + 1);
    f.push_back({info.param, info.min + static_cast<int>(rng() % span)});
  }
  return f;
}

// The first-run state with the random fields applied: slot 1, EDITED (at least one field differs).
inline vtx3::CoreState expectedState(bool keyboardPlayDefault = true) {
  vtx3::CoreState s;
  vtx3::firstRunState(s, keyboardPlayDefault);
  for (const Field& f : randomFields()) s.set(f.param, f.value);
  s.edited = 1;
  return s;
}

inline std::vector<uint8_t> expectedBlob(bool keyboardPlayDefault = true) {
  std::unique_ptr<vtx3::StateBlob> b(new vtx3::StateBlob());
  vtx3::encodeState(expectedState(keyboardPlayDefault), *b);
  return std::vector<uint8_t>(b->data, b->data + b->size);
}

// ParamChanged events expected for one field when starting from the first-run state (slot 1 = INIT).
inline int expectedEvents(vtx3::Param p) {
  for (const Field& f : randomFields())
    if (f.param == p) return f.value != vtx3::paramInfo(p).def ? 1 : 0;
  return 0;
}

}  // namespace vtx3test::acs11
