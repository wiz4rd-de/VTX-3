// Probe point table (all builds) and the capture/injection store (test builds only).
#include "organ/probe.h"

#include <array>

#include "organ/blocks.h"

namespace vcx3::test {

namespace {
using organ::kNumBuses;
using organ::kNumFootages;
using organ::kNumManuals;
using organ::kNumSelectors;
using organ::kNumTones;

constexpr std::array<PointInfo, kNumPoints> kPoints = {{
    {Point::Tone, "Tone", kNumTones, true, false},
    {Point::Bus, "Bus", kNumManuals * kNumBuses, true, true},
    {Point::FilterOut, "FilterOut", kNumManuals * kNumBuses, true, true},
    {Point::POut, "POut", kNumManuals * kNumFootages, true, false},
    {Point::ManualOut, "ManualOut", kNumManuals, true, false},
    {Point::Perc, "Perc", 1, true, false},
    {Point::Click, "Click", 1, true, false},
    {Point::MixerX, "MixerX", 1, true, true},
    {Point::OverdriveOut, "OverdriveOut", 1, true, true},
    {Point::ToneOut, "ToneOut", 1, true, false},
    {Point::RotaryIn, "RotaryIn", 1, false, true},
    {Point::WetLow, "WetLow", 2, false, false},
    {Point::WetHigh, "WetHigh", 2, false, false},
    {Point::RotaryOut, "RotaryOut", 2, false, false},
    {Point::OutputNode, "OutputNode", 2, false, false},
    {Point::DrawbarGain, "DrawbarGain", kNumManuals * kNumFootages, true, false},
    {Point::SelectorGate, "SelectorGate", kNumManuals * kNumSelectors, true, false},
    {Point::PercVolumeGain, "PercVolumeGain", 1, true, false},
    {Point::PercEnvelope, "PercEnvelope", 1, true, false},
    {Point::ClickGain, "ClickGain", 1, true, false},
    {Point::ClickGate, "ClickGate", 1, true, false},
    {Point::BassDb, "BassDb", 1, true, false},
    {Point::TrebleDb, "TrebleDb", 1, true, false},
    {Point::OverdriveRp, "OverdriveRp", 1, true, false},
    {Point::VolumeGain, "VolumeGain", 1, false, false},
    {Point::ExpressionGain, "ExpressionGain", 1, false, false},
    {Point::RotaryMix, "RotaryMix", 1, false, false},
    {Point::RotorRate, "RotorRate", 2, false, false},
    {Point::RotorPhase, "RotorPhase", 2, false, false},
    {Point::BbdDelay, "BbdDelay", 4, false, false},
}};

constexpr bool tableInOrder() {
  for (int i = 0; i < kNumPoints; ++i)
    if (static_cast<int>(kPoints[i].point) != i) return false;
  return true;
}
static_assert(tableInOrder(), "point table must follow the Point enum");
}  // namespace

const PointInfo& pointInfo(Point p) { return kPoints[static_cast<int>(p)]; }

}  // namespace vcx3::test

#if VCX3_TEST_BUILD

namespace vcx3::organ {

namespace {
std::array<int, test::kNumPoints + 1> makeOffsets() {
  std::array<int, test::kNumPoints + 1> o{};
  for (int i = 0; i < test::kNumPoints; ++i) o[i + 1] = o[i] + test::pointInfo(static_cast<test::Point>(i)).count;
  return o;
}
const std::vector<double> kEmpty;
}  // namespace

Probe::Probe() : off_(makeOffsets()), slots_(static_cast<std::size_t>(off_[test::kNumPoints])) {}

bool Probe::valid(test::Point p, int idx) const {
  return static_cast<int>(p) >= 0 && static_cast<int>(p) < test::kNumPoints && idx >= 0 &&
         idx < test::pointInfo(p).count;
}

void Probe::capture(test::Point p, int idx, std::size_t capacity) {
  if (!valid(p, idx)) return;
  Slot& s = slots_[flat(p, idx)];
  s.cap.clear();
  s.cap.reserve(capacity);
  s.capLimit = capacity;
  s.capturing = capacity > 0;
}

void Probe::inject(test::Point p, int idx, std::vector<double> samples) {
  if (!valid(p, idx) || !test::pointInfo(p).injectable) return;
  Slot& s = slots_[flat(p, idx)];
  s.inj = std::move(samples);
  s.injPos = 0;
  s.injecting = true;
}

void Probe::clearCaptures() {
  for (Slot& s : slots_) {
    s.cap.clear();
    s.cap.shrink_to_fit();
    s.capLimit = 0;
    s.capturing = false;
  }
}

void Probe::clearInjections() {
  for (Slot& s : slots_) {
    s.inj.clear();
    s.inj.shrink_to_fit();
    s.injPos = 0;
    s.injecting = false;
  }
}

const std::vector<double>& Probe::captured(test::Point p, int idx) const {
  if (!valid(p, idx)) return kEmpty;
  return slots_[flat(p, idx)].cap;
}

double Probe::last(test::Point p, int idx) const {
  if (!valid(p, idx)) return 0.0;
  return slots_[flat(p, idx)].last;
}

}  // namespace vcx3::organ

#endif
