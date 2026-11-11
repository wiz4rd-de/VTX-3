#include "HostParams.h"

#include <cmath>

#include "vcx3/text.h"

namespace vcx3plug {

using vcx3::Param;

namespace {

juce::String fromUtf8(const std::string& s) { return juce::String::fromUTF8(s.data(), static_cast<int>(s.size())); }

juce::String clip(const juce::String& s, int maxLen) { return maxLen > 0 ? s.substring(0, maxLen) : s; }

// §4.6 choice names (part of the parameter's type, not formatting).
juce::StringArray choicesOf(Param p) {
  if (p == Param::US || p == Param::LS) return {"DRAWBAR", "I", "II", "III"};
  return {"SLOW", "FAST"};  // RF
}

}  // namespace

HostKind hostKind(Param p) {
  if (p == Param::US || p == Param::LS || p == Param::RF) return HostKind::Choice;
  if (p == Param::P4 || p == Param::P3 || p == Param::RO) return HostKind::Bool;
  return HostKind::Int;
}

std::vector<std::unique_ptr<juce::RangedAudioParameter>> HostParams::create() {
  std::vector<std::unique_ptr<juce::RangedAudioParameter>> out;
  for (int i = 0; i < vcx3::kNumHostParams; ++i) {
    const Param p = vcx3::paramAt(i);
    const vcx3::ParamInfo& info = vcx3::paramInfo(p);
    const juce::ParameterID id{info.key, 1};
    const juce::String name = juce::String::fromUTF8(info.name);
    std::unique_ptr<juce::RangedAudioParameter> param;
    switch (hostKind(p)) {
      case HostKind::Int:
        param = std::make_unique<juce::AudioParameterInt>(
            id, name, info.min, info.max, info.def,
            juce::AudioParameterIntAttributes()
                .withStringFromValueFunction([this, i](int v, int maxLen) { return clip(text(i, v), maxLen); })
                .withValueFromStringFunction([this, i](const juce::String& t) { return parse(i, t); }));
        break;
      case HostKind::Bool:
        param = std::make_unique<juce::AudioParameterBool>(
            id, name, info.def != 0,
            juce::AudioParameterBoolAttributes()
                .withStringFromValueFunction([this, i](bool v, int maxLen) { return clip(text(i, v ? 1 : 0), maxLen); })
                .withValueFromStringFunction([this, i](const juce::String& t) { return parse(i, t) != 0; }));
        break;
      case HostKind::Choice:
        param = std::make_unique<juce::AudioParameterChoice>(
            id, name, choicesOf(p), info.def,
            juce::AudioParameterChoiceAttributes()
                .withStringFromValueFunction([this, i](int v, int maxLen) { return clip(text(i, v), maxLen); })
                .withValueFromStringFunction([this, i](const juce::String& t) { return parse(i, t); }));
        break;
    }
    params_[static_cast<std::size_t>(i)] = param.get();
    out.push_back(std::move(param));
  }
  return out;
}

int HostParams::toInt(int index, float normalised) const {
  const float plain = at(index).convertFrom0to1(juce::jlimit(0.0f, 1.0f, normalised));
  const vcx3::ParamInfo& info = vcx3::paramInfo(vcx3::paramAt(index));
  return juce::jlimit(static_cast<int>(info.min), static_cast<int>(info.max), static_cast<int>(std::lround(plain)));
}

float HostParams::toNormalised(int index, int v) const {
  return at(index).convertTo0to1(static_cast<float>(v));
}

juce::String HostParams::text(int index, int v) const {
  return fromUtf8(vcx3::text::hostValue(vcx3::paramAt(index), v, drawbarLaw()));
}

// Host text entry (§4.6): the same input as typed entry on the panel (R-U1) for knobs and drawbars, parsed by
// the core. A host may also write back a string it displayed, so an exact value string is accepted too; for
// Bool and Choice parameters (no typed entry on the panel) the value strings, case-insensitively, or the
// stored integer. Anything else keeps the current value (a non-number reverts, R-U1).
int HostParams::parse(int index, const juce::String& typed) const {
  const Param p = vcx3::paramAt(index);
  const vcx3::ParamInfo& info = vcx3::paramInfo(p);
  const juce::String t = typed.trim();
  if (hostKind(p) == HostKind::Int) {
    int v = 0;
    const std::string utf8 = t.toStdString();
    if (vcx3::text::parseTyped(p, utf8, v)) return v;
    for (int k = info.min; k <= info.max; ++k)
      if (text(index, k) == t) return k;
    return currentInt(index);
  }
  for (int k = info.min; k <= info.max; ++k) {
    const juce::String s = text(index, k);
    if (s.isNotEmpty() && s.equalsIgnoreCase(t)) return k;
  }
  const juce::StringArray names =
      hostKind(p) == HostKind::Choice ? choicesOf(p) : juce::StringArray{"OFF", "ON"};
  for (int k = 0; k < names.size(); ++k)
    if (names[k].equalsIgnoreCase(t)) return k;
  if (t.containsOnly("0123456789") && t.isNotEmpty()) {
    const int v = t.getIntValue();
    if (v >= info.min && v <= info.max) return v;
  }
  return currentInt(index);
}

}  // namespace vcx3plug
