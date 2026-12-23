// VTX-3 parameter identifiers: every registration field (§4.1), performance setting (§4.2), setting (§4.4)
// and service trim (§4.4) is one Param. All values are integers as stored (§4.1, §4.4: trims as integer
// multiples of their step). The first 32 Params are the host parameters of §4.6, in host order.
#pragma once

#include <cstdint>

namespace vtx3 {

enum class Param : uint8_t {
  // Registration fields, §4.1 order (index 0..29). Drawbars are in panel order 16' 5 1/3' 8' 4' 2 2/3' 2'
  // 1 3/5' 1 1/3' 1'.
  U1, U2, U3, U4, U5, U6, U7, U8, U9, US,
  L1, L2, L3, L4, L5, L6, L7, L8, L9, LS,
  P4, P3, PV, PD, KC, OD, BA, TR, RO, RF,
  // Performance settings, §4.2 (Volume and Tune are host parameters 30 and 31).
  Volume, Tune, Expression, UpperChannel, LowerChannel,
  // Settings, §4.4.
  Mode, RotaryOutput, KeyboardPlay, Zoom, WindowScale,
  // Service trims, §4.4, as integer multiples of their step.
  TrimSlowLow, TrimSlowHigh, TrimDepthLow, TrimDepthHigh, TrimAmDepth, TrimDrawbarLaw,
  // Setting added in v1.8 (§4.4); last, so that the earlier indices keep their values.
  TopFilters,
  Count
};

constexpr int kNumParams = static_cast<int>(Param::Count);   // 47
constexpr int kNumRegistrationFields = 30;                    // U1 .. RF
constexpr int kNumHostParams = 32;                            // U1 .. RF, Volume, Tune
constexpr int kNumGlobalParams = kNumParams - kNumRegistrationFields;  // Volume .. TopFilters
constexpr int kNumTrims = 6;
constexpr int kNumSlots = 64;
constexpr int kNameMaxChars = 12;
constexpr int kNumDrawbars = 9;

constexpr int index(Param p) { return static_cast<int>(p); }
constexpr Param paramAt(int i) { return static_cast<Param>(i); }
constexpr bool isRegistrationField(Param p) { return index(p) < kNumRegistrationFields; }
constexpr bool isHostParam(Param p) { return index(p) < kNumHostParams; }
constexpr bool isTrim(Param p) { return p >= Param::TrimSlowLow && p <= Param::TrimDrawbarLaw; }
constexpr Param upperDrawbar(int footage) { return paramAt(index(Param::U1) + footage); }  // footage 0..8
constexpr Param lowerDrawbar(int footage) { return paramAt(index(Param::L1) + footage); }

// Special values.
constexpr int kChannelAll = 0;        // UpperChannel: 0 = ALL, 1..16 = channel
constexpr int kZoomFit = 0;           // Zoom: 0 = Fit, otherwise 50, 60, ... 200 (percent)
constexpr int kWindowScaleUnset = 0;  // WindowScale: 0 = no desktop window opened yet, else 500..2000 (per mille)

enum class ParamKind : uint8_t { Registration, Performance, Setting, Trim };

struct ParamInfo {
  Param param;
  const char* key;    // bridge key; equals the host parameter ID of §4.6 for host parameters
  const char* name;   // legend / host display name (§2, §4.6); nullptr where none is defined
  int16_t min;
  int16_t max;
  int16_t def;        // INIT (§4.1) or default (§4.2, §4.4)
  int16_t step;       // allowed values are min + k*step (Zoom: 0 or 50..200 step 10, see isValidValue)
  ParamKind kind;
  bool saved;         // part of the state blob (§4.7); everything except Expression
};

// The table of all 47 params, indexed by index(Param).
const ParamInfo& paramInfo(Param p);
// Looks up a bridge key (`u_8`, `g_volume`, `trim_law`, ...). Returns false if unknown.
bool paramFromKey(const char* key, Param& out);
// True if v is a value the param can hold (range and step; Zoom: 0 or 50..200 in steps of 10;
// WindowScale: 0 or 500..2000).
bool isValidValue(Param p, int v);

}  // namespace vtx3
