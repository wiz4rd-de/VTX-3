// The parameter table of vtx3/params.h (§4.1, §4.2, §4.4, §4.6).
#include "vtx3/params.h"

#include <array>
#include <cstring>

namespace vtx3 {

namespace {

using K = ParamKind;

constexpr std::array<ParamInfo, kNumParams> kParams = {{
    // param, bridge key / host ID, legend, min, max, def, step, kind, saved
    {Param::U1, "u_16", "Upper 16'", 0, 8, 8, 1, K::Registration, true},
    {Param::U2, "u_513", "Upper 5 1/3'", 0, 8, 8, 1, K::Registration, true},
    {Param::U3, "u_8", "Upper 8'", 0, 8, 8, 1, K::Registration, true},
    {Param::U4, "u_4", "Upper 4'", 0, 8, 0, 1, K::Registration, true},
    {Param::U5, "u_223", "Upper 2 2/3'", 0, 8, 0, 1, K::Registration, true},
    {Param::U6, "u_2", "Upper 2'", 0, 8, 0, 1, K::Registration, true},
    {Param::U7, "u_135", "Upper 1 3/5'", 0, 8, 0, 1, K::Registration, true},
    {Param::U8, "u_113", "Upper 1 1/3'", 0, 8, 0, 1, K::Registration, true},
    {Param::U9, "u_1", "Upper 1'", 0, 8, 0, 1, K::Registration, true},
    {Param::US, "u_sel", "Upper selector", 0, 3, 0, 1, K::Registration, true},
    {Param::L1, "l_16", "Lower 16'", 0, 8, 0, 1, K::Registration, true},
    {Param::L2, "l_513", "Lower 5 1/3'", 0, 8, 0, 1, K::Registration, true},
    {Param::L3, "l_8", "Lower 8'", 0, 8, 8, 1, K::Registration, true},
    {Param::L4, "l_4", "Lower 4'", 0, 8, 8, 1, K::Registration, true},
    {Param::L5, "l_223", "Lower 2 2/3'", 0, 8, 0, 1, K::Registration, true},
    {Param::L6, "l_2", "Lower 2'", 0, 8, 0, 1, K::Registration, true},
    {Param::L7, "l_135", "Lower 1 3/5'", 0, 8, 0, 1, K::Registration, true},
    {Param::L8, "l_113", "Lower 1 1/3'", 0, 8, 0, 1, K::Registration, true},
    {Param::L9, "l_1", "Lower 1'", 0, 8, 0, 1, K::Registration, true},
    {Param::LS, "l_sel", "Lower selector", 0, 3, 0, 1, K::Registration, true},
    {Param::P4, "perc_4", "Percussion 4'", 0, 1, 0, 1, K::Registration, true},
    {Param::P3, "perc_223", "Percussion 2 2/3'", 0, 1, 0, 1, K::Registration, true},
    {Param::PV, "perc_vol", "Percussion volume", 0, 127, 100, 1, K::Registration, true},
    {Param::PD, "perc_decay", "Percussion decay", 0, 127, 40, 1, K::Registration, true},
    {Param::KC, "click", "Key click", 0, 127, 40, 1, K::Registration, true},
    {Param::OD, "overdrive", "Overdrive", 0, 127, 0, 1, K::Registration, true},
    {Param::BA, "bass", "Bass", 0, 127, 64, 1, K::Registration, true},
    {Param::TR, "treble", "Treble", 0, 127, 64, 1, K::Registration, true},
    {Param::RO, "rot_on", "Rotary on", 0, 1, 0, 1, K::Registration, true},
    {Param::RF, "rot_fast", "Rotary speed", 0, 1, 0, 1, K::Registration, true},
    {Param::Volume, "g_volume", "Volume", 0, 127, 100, 1, K::Performance, true},
    {Param::Tune, "g_tune", "Tune", 0, 127, 64, 1, K::Performance, true},
    {Param::Expression, "expression", "Expression", 0, 127, 127, 1, K::Performance, false},
    {Param::UpperChannel, "ch_upper", "Upper receive channel", 0, 16, 0, 1, K::Performance, true},
    {Param::LowerChannel, "ch_lower", "Lower receive channel", 1, 16, 2, 1, K::Performance, true},
    {Param::Mode, "mode", "Mode", 0, 1, 0, 1, K::Setting, true},
    {Param::RotaryOutput, "rot_stereo", "Rotary output", 0, 1, 0, 1, K::Setting, true},
    {Param::KeyboardPlay, "kbd_play", "Computer keyboard play", 0, 1, 1, 1, K::Setting, true},
    {Param::Zoom, "zoom", "Zoom", 0, 200, 0, 10, K::Setting, true},
    {Param::WindowScale, "window_scale", "Window scale", 0, 2000, 0, 1, K::Setting, true},
    {Param::TrimSlowLow, "trim_slow_low", "Low rotor slow rate", 20, 200, 70, 1, K::Trim, true},
    {Param::TrimSlowHigh, "trim_slow_high", "High rotor slow rate", 20, 200, 83, 1, K::Trim, true},
    {Param::TrimDepthLow, "trim_depth_low", "Low rotor depth", 0, 200, 100, 1, K::Trim, true},
    {Param::TrimDepthHigh, "trim_depth_high", "High rotor depth", 0, 200, 100, 1, K::Trim, true},
    {Param::TrimAmDepth, "trim_am", "High rotor AM depth", 0, 100, 35, 1, K::Trim, true},
    {Param::TrimDrawbarLaw, "trim_law", "Drawbar law", 20, 40, 30, 1, K::Trim, true},
    {Param::TopFilters, "top_filters", "Top filters", 0, 1, 0, 1, K::Setting, true},
}};

constexpr bool tableInOrder() {
  for (int i = 0; i < kNumParams; ++i)
    if (index(kParams[i].param) != i) return false;
  return true;
}
static_assert(tableInOrder(), "parameter table must follow the Param enum");

}  // namespace

const ParamInfo& paramInfo(Param p) { return kParams[index(p)]; }

bool paramFromKey(const char* key, Param& out) {
  if (key == nullptr) return false;
  for (const ParamInfo& i : kParams) {
    if (std::strcmp(i.key, key) == 0) {
      out = i.param;
      return true;
    }
  }
  return false;
}

bool isValidValue(Param p, int v) {
  const ParamInfo& i = paramInfo(p);
  if (p == Param::Zoom) return v == kZoomFit || (v >= 50 && v <= 200 && v % 10 == 0);
  if (p == Param::WindowScale) return v == kWindowScaleUnset || (v >= 500 && v <= 2000);
  return v >= i.min && v <= i.max;
}

}  // namespace vtx3
