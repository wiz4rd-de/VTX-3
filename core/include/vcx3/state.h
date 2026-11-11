// Plain data types for registrations, the bank and the saved state (§4.1, §4.3, §4.7).
#pragma once

#include <cstddef>
#include <cstdint>

#include "vcx3/params.h"

namespace vcx3 {

// The 30 registration fields in §4.1 order (index(Param::U1) .. index(Param::RF)).
struct Registration {
  uint8_t field[kNumRegistrationFields];
};

// A registration with its name. The name is already normalised (§4.3): 0..12 bytes of ASCII 0x20..0x7E,
// no trailing spaces; bytes after nameLen are zero.
struct NamedRegistration {
  Registration reg;
  uint8_t nameLen;
  char name[kNameMaxChars];
};

// Everything that lives in the core: the bank, the panel state, and every global param (performance
// settings, settings, trims). Expression is held here but is not saved (§4.2).
struct CoreState {
  NamedRegistration bank[kNumSlots];   // slot s (1..64) is bank[s - 1]
  NamedRegistration panel;             // panel state and its name
  uint8_t currentSlot;                 // 1..64
  uint8_t edited;                      // 1 = EDITED, 0 = CLEAN (R-P2)
  int16_t global[kNumGlobalParams];    // Param::Volume .. Param::TrimDrawbarLaw at index(p) - 30

  int get(Param p) const {
    return isRegistrationField(p) ? panel.reg.field[index(p)] : global[index(p) - kNumRegistrationFields];
  }
  void set(Param p, int v) {
    if (isRegistrationField(p)) panel.reg.field[index(p)] = static_cast<uint8_t>(v);
    else global[index(p) - kNumRegistrationFields] = static_cast<int16_t>(v);
  }
};

// A serialised state blob (§4.7). Fixed capacity so that the type is a POD that can be handed between
// threads without allocation; blobs longer than kCapacity (a far-future version) are treated as
// unreadable. The version-1 layout is documented in docs/STATE.md (S7).
struct StateBlob {
  static constexpr uint32_t kCapacity = 64 * 1024;
  uint32_t size = 0;
  uint8_t data[kCapacity];
};

}  // namespace vcx3
