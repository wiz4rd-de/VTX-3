// State blob codec (§4.7) and the first-run state (R-D4). The first-run state and INIT registration are
// final; the blob encoding is a zero stub (empty blob / "Empty" or "Corrupt") filled by slice S7, which also
// replaces the all-INIT bank by the embedded default bank (§15.3).
#include "vcx3/state_codec.h"

#include <cstring>

namespace vcx3 {

NamedRegistration initRegistration() {
  NamedRegistration r{};
  for (int i = 0; i < kNumRegistrationFields; ++i) r.reg.field[i] = static_cast<uint8_t>(paramInfo(paramAt(i)).def);
  r.nameLen = 4;
  std::memcpy(r.name, "INIT", 4);
  return r;
}

void firstRunState(CoreState& out, bool keyboardPlayDefault) {
  std::memset(&out, 0, sizeof out);
  const NamedRegistration init = initRegistration();
  for (int s = 0; s < kNumSlots; ++s) out.bank[s] = init;
  out.panel = out.bank[0];
  out.currentSlot = 1;
  out.edited = 0;
  for (int i = kNumRegistrationFields; i < kNumParams; ++i) out.set(paramAt(i), paramInfo(paramAt(i)).def);
  out.set(Param::KeyboardPlay, keyboardPlayDefault ? 1 : 0);
}

LoadResult decodeState(const StateBlob& blob, CoreState& out) {
  (void)out;
  return blob.size == 0 ? LoadResult::Empty : LoadResult::Corrupt;
}

void encodeState(const CoreState& s, StateBlob& blob) {
  (void)s;
  blob.size = 0;
}

}  // namespace vcx3
