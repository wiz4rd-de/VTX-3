// R-E3 key scan, see keyscan.h.
#include "organ/keyscan.h"

#include <cstring>

namespace vtx3::organ {

void KeyScan::reset() {
  std::memset(holder_, -1, sizeof holder_);
  std::memset(count_, 0, sizeof count_);
  down_[0] = down_[1] = 0;
  latched_[0] = latched_[1] = 0;
}

void KeyScan::recompute(int manual, int key) {
  const KeyMask bit = KeyMask{1} << (key - 1);
  if (count_[manual][key - 1] > 0) down_[manual] |= bit;
  else down_[manual] &= ~bit;
}

bool KeyScan::press(int source, int manual, int key) {
  if (source < 0 || source >= kNumSources || manual < 0 || manual > 1 || key < 1 || key > kNumKeys) return false;
  int8_t& h = holder_[source][key - 1];
  if (h >= 0) return false;   // the source already holds this key (on either manual)
  h = static_cast<int8_t>(manual);
  ++count_[manual][key - 1];
  recompute(manual, key);
  return true;
}

bool KeyScan::release(int source, int key) {
  if (source < 0 || source >= kNumSources || key < 1 || key > kNumKeys) return false;
  int8_t& h = holder_[source][key - 1];
  if (h < 0) return false;
  const int manual = h;
  h = -1;
  --count_[manual][key - 1];
  recompute(manual, key);
  return true;
}

void KeyScan::releaseSources(uint32_t sourceMask, unsigned manualMask) {
  for (int s = 0; s < kNumSources; ++s) {
    if (!((sourceMask >> s) & 1u)) continue;
    for (int k = 1; k <= kNumKeys; ++k) {
      const int8_t h = holder_[s][k - 1];
      if (h >= 0 && ((manualMask >> h) & 1u)) release(s, k);
    }
  }
}

void KeyScan::releaseManual(int manual) {
  releaseSources((1u << kNumSources) - 1u, 1u << manual);
}

void KeyScan::latch(LatchResult& out, const bool force[2], const KeyMask forced[2]) {
  const KeyMask prevUpper = latched_[0];
  out.keyDownTrigger = false;
  for (int m = 0; m < 2; ++m) {
    const KeyMask next = force[m] ? (forced[m] & kAllKeys) : down_[m];
    out.newlyDown[m] = next & ~latched_[m];
    out.changed[m] = next != latched_[m];
    latched_[m] = next;
    out.latched[m] = next;
    if (out.newlyDown[m] != 0) out.keyDownTrigger = true;
  }
  out.anyKeyTrigger = (prevUpper == 0) && (latched_[0] != 0);
}

}  // namespace vtx3::organ
