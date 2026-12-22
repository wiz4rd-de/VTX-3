#include "common/harness.h"

#include <algorithm>

#include "vtx3/command.h"
#include "vtx3/event.h"

namespace vtx3test {

using vtx3::Command;
using vtx3::Instrument;
using vtx3::Source;

std::vector<ParamValue> testRegistration(std::initializer_list<ParamValue> overrides) {
  std::vector<ParamValue> r;
  r.emplace_back(Param::Mode, 0);
  for (int f = 0; f < 9; ++f) {
    r.emplace_back(vtx3::upperDrawbar(f), 0);
    r.emplace_back(vtx3::lowerDrawbar(f), 0);
  }
  r.emplace_back(Param::US, 0);
  r.emplace_back(Param::LS, 0);
  r.emplace_back(Param::P4, 0);
  r.emplace_back(Param::P3, 0);
  r.emplace_back(Param::PV, 127);
  r.emplace_back(Param::PD, 64);
  r.emplace_back(Param::KC, 0);
  r.emplace_back(Param::OD, 0);
  r.emplace_back(Param::BA, 64);
  r.emplace_back(Param::TR, 64);
  r.emplace_back(Param::RO, 0);
  r.emplace_back(Param::RF, 0);
  r.emplace_back(Param::Volume, 127);
  r.emplace_back(Param::Expression, 127);
  r.emplace_back(Param::Tune, 64);
  for (int i = vtx3::index(Param::TrimSlowLow); i <= vtx3::index(Param::TrimDrawbarLaw); ++i)
    r.emplace_back(vtx3::paramAt(i), vtx3::paramInfo(vtx3::paramAt(i)).def);
  r.emplace_back(Param::RotaryOutput, 0);
  r.emplace_back(Param::TopFilters, 0);
  for (const ParamValue& o : overrides) r.push_back(o);
  return r;
}

void drainEvents(Instrument& inst) {
  vtx3::Event e;
  while (inst.pollEvent(e)) {
  }
}

void applyParamsIdle(Instrument& inst, const std::vector<ParamValue>& params) {
  for (const ParamValue& pv : params) {
    // The command queue holds 1024 commands; apply in batches.
    while (!inst.post(Command::setParam(pv.first, pv.second, Source::Test))) inst.idle();
  }
  inst.idle();
  drainEvents(inst);
}

std::unique_ptr<Instrument> makeTestInstrument(double fs, std::initializer_list<ParamValue> overrides, int maxBlock) {
  std::unique_ptr<Instrument> inst(new Instrument(fs, maxBlock));
  applyParamsIdle(*inst, testRegistration(overrides));
  inst->prepare(fs, maxBlock);
  drainEvents(*inst);
  return inst;
}

namespace {
void send(Instrument& inst, std::initializer_list<uint8_t> bytes, int offset) {
  std::vector<uint8_t> b(bytes);
  inst.midi(b.data(), static_cast<int>(b.size()), offset);
}
}  // namespace

void noteOn(Instrument& inst, int note, int offset, int channel, int velocity) {
  send(inst, {static_cast<uint8_t>(0x90 | ((channel - 1) & 15)), static_cast<uint8_t>(note & 127),
              static_cast<uint8_t>(velocity & 127)}, offset);
}

void noteOff(Instrument& inst, int note, int offset, int channel) {
  send(inst, {static_cast<uint8_t>(0x80 | ((channel - 1) & 15)), static_cast<uint8_t>(note & 127), 0}, offset);
}

void controlChange(Instrument& inst, int cc, int value, int offset, int channel) {
  send(inst, {static_cast<uint8_t>(0xB0 | ((channel - 1) & 15)), static_cast<uint8_t>(cc & 127),
              static_cast<uint8_t>(value & 127)}, offset);
}

void programChange(Instrument& inst, int program, int offset, int channel) {
  send(inst, {static_cast<uint8_t>(0xC0 | ((channel - 1) & 15)), static_cast<uint8_t>(program & 127)}, offset);
}

Stereo render(Instrument& inst, int64_t n, int block) {
  Stereo s;
  s.L.resize(static_cast<std::size_t>(n));
  s.R.resize(static_cast<std::size_t>(n));
  int64_t done = 0;
  while (done < n) {
    const int b = static_cast<int>(std::min<int64_t>(block, n - done));
    inst.render(s.L.data() + done, s.R.data() + done, b);
    done += b;
  }
  return s;
}

Stereo renderStream(Instrument& inst, const std::vector<TimedMidi>& midi, int64_t total, int block,
                    const std::vector<TimedCommand>& commands) {
  Stereo s;
  vtx3::test::TestAccess ta(inst);
  for (const TimedCommand& c : commands) ta.postAt(c.cmd, c.pos);
  if (block <= 0) {
    // n = 0 is a no-op: render() with 0 samples, as often as the stream would need.
    for (std::size_t i = 0; i < midi.size(); ++i) inst.render(nullptr, nullptr, 0);
    float dummy = 0.0f;
    inst.render(&dummy, &dummy, 0);
    return s;
  }
  s.L.resize(static_cast<std::size_t>(total));
  s.R.resize(static_cast<std::size_t>(total));
  std::size_t next = 0;
  int64_t start = ta.hostPosition();
  const int64_t base = start;
  while (start - base < total) {
    const int b = static_cast<int>(std::min<int64_t>(block, total - (start - base)));
    while (next < midi.size() && midi[next].pos < start + b) {
      const int off = static_cast<int>(std::max<int64_t>(0, midi[next].pos - start));
      inst.midi(midi[next].bytes.data(), static_cast<int>(midi[next].bytes.size()), off);
      ++next;
    }
    inst.render(s.L.data() + (start - base), s.R.data() + (start - base), b);
    start += b;
  }
  return s;
}

}  // namespace vtx3test
