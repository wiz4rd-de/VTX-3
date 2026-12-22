// State blob encoding and decoding (§4.7, R-D1, R-D4), the first-run state and the default bank (§15.3).
// Implemented in core/panel/state_codec.cpp; the byte layout is documented in docs/STATE.md. Safe on any
// thread and allocation-free, except the first call of defaultBank() / firstRunState() in the process, which
// parses the embedded default bank once (the Instrument constructor makes that call).
#pragma once

#include <cstddef>
#include <cstdint>

#include "vtx3/state.h"

namespace vtx3 {

enum class LoadResult {
  Ok,               // version 1 or 2: loaded
  OkNewerVersion,   // newer version: the fields known here were loaded, no notice
  Empty,            // zero-length blob: first-run state, no notice
  Corrupt,          // bad magic / CRC / truncation / version 0: first-run state + notice "State was reset."
};

// Decodes `blob` into `out` (valid for Ok and OkNewerVersion). Fields outside their range read as their
// INIT / default value (§4.1); names are normalised (§4.3). Expression is 127 (not saved, §4.2).
LoadResult decodeState(const StateBlob& blob, CoreState& out);

// Encodes the saved part of `s` (everything except Expression) as a version-2 blob.
void encodeState(const CoreState& s, StateBlob& blob);

// R-D4 first-run state: the default bank (§15.3), slot 1 loaded, CLEAN, the §4.2/§4.4 defaults and default
// trims; KeyboardPlay = keyboardPlayDefault (§4.4: on for standalone and web, off for the plugin).
void firstRunState(CoreState& out, bool keyboardPlayDefault);

// The INIT registration (R-P4) with the name `INIT`.
NamedRegistration initRegistration();

// The 64 slots of the default bank (§15.3), parsed from banks/vtx3-default.vtx3bank as embedded at build
// time; all INIT if the build embedded none (defaultBankEmbedded() == false).
const NamedRegistration* defaultBank();
bool defaultBankEmbedded();

// CRC-32 (IEEE 802.3, reflected polynomial 0xEDB88320, init and final XOR 0xFFFFFFFF), as used by the blob.
uint32_t crc32(const uint8_t* data, std::size_t n);

}  // namespace vtx3
