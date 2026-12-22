// Signal-chain glue, see organ.h.
#include "organ/organ.h"

#include <cstring>
#include <initializer_list>

namespace vtx3::organ {

using test::Point;

Organ::Organ()
    : tones_(new ToneBlock()),
      bus_{std::unique_ptr<BusBlock>(new BusBlock()), std::unique_ptr<BusBlock>(new BusBlock())},
      fout_{std::unique_ptr<BusBlock>(new BusBlock()), std::unique_ptr<BusBlock>(new BusBlock())},
      pout_{std::unique_ptr<FootageBlock>(new FootageBlock()), std::unique_ptr<FootageBlock>(new FootageBlock())},
      lines_(new Lines()) {}

void Organ::prepare(int hostRate) {
  (void)harpMap();   // static initialisation here, never on the audio thread
  hostRate_ = hostRate;
  voiceRate_ = hostRate * kOversample;
  tonegen_.prepare(voiceRate_);
  for (int m = 0; m < kNumManuals; ++m) {
    filters_[m].prepare(voiceRate_);
    topSplit_[m].prepare(voiceRate_);
    summers_[m].prepare(voiceRate_);
    mixers_[m].prepare(voiceRate_);
  }
  perc_.prepare(voiceRate_);
  click_.prepare(voiceRate_);
  overdrive_.prepare(voiceRate_);
  tone_.prepare(voiceRate_);
  decim_.prepare(hostRate_);
  rotary_.prepare(hostRate_);
  output_.prepare(hostRate_);
}

void Organ::reset(const EngineParams& p) {
  dual_ = p.dual();
  tonegen_.setTune(p.get(Param::Tune));
  tonegen_.reset();
  for (int m = 0; m < kNumManuals; ++m) {
    buses_[m].reset();
    filters_[m].reset();
    topSplit_[m].reset(p);
    summers_[m].reset();
    mixers_[m].reset(p, m);
  }
  perc_.reset(p);
  click_.reset(p);
  overdrive_.reset(p);
  tone_.reset(p);
  decim_.reset();
  rotary_.reset(p);
  output_.reset(p);
}

void Organ::frame(const EngineParams& p, const LatchResult& keys, const FrameCtx& ctx) {
  if (p.get(Param::Tune) != tonegen_.tune()) tonegen_.setTune(p.get(Param::Tune));
  const bool dual = p.dual();
  if (dual && !dual_) {
    // R-E13: on Single -> Dual the lower manual's filter and summer states start at zero.
    buses_[1].reset();
    filters_[1].reset();
    topSplit_[1].reset(p);
    summers_[1].reset();
    mixers_[1].reset(p, 1);
  }
  dual_ = dual;
  for (int m = 0; m < kNumManuals; ++m)
    if (keys.changed[m]) {
      buses_[m].setLatched(keys.latched[m]);
      topSplit_[m].setLatched(keys.latched[m]);
    }
  topSplit_[0].onFrame(p);
  if (dual_) topSplit_[1].onFrame(p);
  mixers_[0].onFrame(p, 0, ctx);
  if (dual_) mixers_[1].onFrame(p, 1, ctx);
  perc_.onFrame(p, ctx);
  click_.onFrame(p, ctx);
  overdrive_.onFrame(p, ctx);
  tone_.onFrame(p, ctx);
  rotary_.onFrame(p, ctx);
  output_.onFrame(p, ctx);
}

void Organ::render(float* L, float* R, int n, const FrameCtx& ctx) {
  while (n > 0) {
    const int h = n < kHostChunk ? n : kHostChunk;
    renderChunk(L, R != nullptr ? R : lines_->rScratch, h, ctx);
    L += h;
    if (R != nullptr) R += h;
    n -= h;
  }
}

void Organ::renderChunk(float* L, float* R, int h, const FrameCtx& ctx) {
  const int nv = h * kOversample;
  Lines& ln = *lines_;
  ToneBlock& tones = *tones_;

  tonegen_.render(tones, nv);
  if (probe_)
    for (int t = 0; t < kNumTones; ++t) VTX3_SIGNAL(probe_, Point::Tone, t, tones.t[t], nv);

  for (int m = 0; m < kNumManuals; ++m) {
    BusBlock& bus = *bus_[m];
    BusBlock& fout = *fout_[m];
    FootageBlock& pout = *pout_[m];
    if (m == 1 && !dual_) {
      // Single mode: the lower manual is not rendered (R-E13). Test builds report silence at its points.
      std::memset(ln.m[1], 0, sizeof(double) * static_cast<std::size_t>(nv));
      if (probe_) {
        for (int b = 0; b < kNumBuses; ++b) std::memset(bus.b[b], 0, sizeof(double) * static_cast<std::size_t>(nv));
        for (int f = 0; f < kNumFootages; ++f) std::memset(pout.p[f], 0, sizeof(double) * static_cast<std::size_t>(nv));
        for (int b = 0; b < kNumBuses; ++b) {
          VTX3_SIGNAL(probe_, Point::Bus, kNumBuses + b, bus.b[b], nv);
          VTX3_SIGNAL(probe_, Point::FilterOut, kNumBuses + b, bus.b[b], nv);
        }
        for (int f = 0; f < kNumFootages; ++f) VTX3_SIGNAL(probe_, Point::POut, kNumFootages + f, pout.p[f], nv);
        VTX3_SIGNAL(probe_, Point::ManualOut, 1, ln.m[1], nv);
      }
      continue;
    }
    buses_[m].render(tones, bus, nv);
    if (probe_)
      for (int b = 0; b < kNumBuses; ++b) VTX3_SIGNAL(probe_, Point::Bus, m * kNumBuses + b, bus.b[b], nv);
    filters_[m].process(bus, fout, nv, ctx);
    topSplit_[m].process(tones, fout, nv, ctx);
    if (probe_)
      for (int b = 0; b < kNumBuses; ++b) VTX3_SIGNAL(probe_, Point::FilterOut, m * kNumBuses + b, fout.b[b], nv);
    summers_[m].process(fout, pout, nv, ctx);
    if (probe_)
      for (int f = 0; f < kNumFootages; ++f) VTX3_SIGNAL(probe_, Point::POut, m * kNumFootages + f, pout.p[f], nv);
    mixers_[m].process(pout, ln.m[m], nv, ctx);
    VTX3_SIGNAL(probe_, Point::ManualOut, m, ln.m[m], nv);
  }

  // R-E8 percussion from the upper 4' (footage 3) and 2 2/3' (footage 4) (P) outputs.
  perc_.process(pout_[0]->p[3], pout_[0]->p[4], ln.perc, nv, ctx);
  VTX3_SIGNAL(probe_, Point::Perc, 0, ln.perc, nv);
  click_.process(ln.click, nv, ctx);
  VTX3_SIGNAL(probe_, Point::Click, 0, ln.click, nv);

  // R-E7 mixer output, summed in the order of the spec.
  for (int i = 0; i < nv; ++i) ln.x[i] = ((ln.m[0][i] + ln.m[1][i]) + ln.perc[i]) + ln.click[i];
  VTX3_SIGNAL(probe_, Point::MixerX, 0, ln.x, nv);

  overdrive_.process(ln.x, ln.y, nv, ctx);
  VTX3_SIGNAL(probe_, Point::OverdriveOut, 0, ln.y, nv);
  tone_.process(ln.y, ln.t, nv, ctx);
  VTX3_SIGNAL(probe_, Point::ToneOut, 0, ln.t, nv);

  decim_.process(ln.t, ln.rin, h, ctx);
  VTX3_SIGNAL(probe_, Point::RotaryIn, 0, ln.rin, h);

  const RotaryIo io{{ln.out[0], ln.out[1]}, {ln.wetLow[0], ln.wetLow[1]}, {ln.wetHigh[0], ln.wetHigh[1]}};
  rotary_.process(ln.rin, io, h, ctx);
  for (int c = 0; c < 2; ++c) {
    VTX3_SIGNAL(probe_, Point::WetLow, c, ln.wetLow[c], h);
    VTX3_SIGNAL(probe_, Point::WetHigh, c, ln.wetHigh[c], h);
    VTX3_SIGNAL(probe_, Point::RotaryOut, c, ln.out[c], h);
  }

  const double* const outs[2] = {ln.out[0], ln.out[1]};
  double* const nodes[2] = {ln.node[0], ln.node[1]};
  output_.process(outs, nodes, L, R, h, ctx);
  for (int c = 0; c < 2; ++c) VTX3_SIGNAL(probe_, Point::OutputNode, c, ln.node[c], h);
}

void Organ::attachProbe(Probe* p) {
  probe_ = p;
  tonegen_.attachProbe(p);
  for (int m = 0; m < kNumManuals; ++m) {
    filters_[m].attachProbe(p);
    summers_[m].attachProbe(p);
    mixers_[m].attachProbe(p);
  }
  perc_.attachProbe(p);
  click_.attachProbe(p);
  overdrive_.attachProbe(p);
  tone_.attachProbe(p);
  decim_.attachProbe(p);
  rotary_.attachProbe(p);
  output_.attachProbe(p);
}

double Organ::readState(test::Point p, int idx) const {
  switch (p) {
    case Point::DrawbarGain: return mixers_[idx / kNumFootages].drawbarGain(idx % kNumFootages);
    case Point::SelectorGate: return mixers_[idx / kNumSelectors].gate(idx % kNumSelectors);
    case Point::PercVolumeGain: return perc_.volumeGain();
    case Point::PercEnvelope: return perc_.envelope();
    case Point::ClickGain: return click_.gain();
    case Point::ClickGate: return click_.gateOpen() ? 1.0 : 0.0;
    case Point::BassDb: return tone_.bassDb();
    case Point::TrebleDb: return tone_.trebleDb();
    case Point::OverdriveRp: return overdrive_.potResistance();
    case Point::VolumeGain: return output_.volumeGain();
    case Point::ExpressionGain: return output_.expressionGain();
    case Point::RotaryMix: return rotary_.mix();
    case Point::RotorRate: return rotary_.rate(idx);
    case Point::RotorPhase: return rotary_.phase(idx);
    case Point::BbdDelay: return rotary_.delay(idx / 2, idx % 2);
    default: break;
  }
#if VTX3_TEST_BUILD
  if (probe_) return probe_->last(p, idx);
#endif
  return 0.0;
}

#if VTX3_TEST_BUILD
void Organ::forEachState(StateVisitor& v) const {
  tonegen_.forEachState(v);
  for (int m = 0; m < kNumManuals; ++m) {
    filters_[m].forEachState(v);
    topSplit_[m].forEachState(v);
    summers_[m].forEachState(v);
    mixers_[m].forEachState(v);
  }
  perc_.forEachState(v);
  click_.forEachState(v);
  overdrive_.forEachState(v);
  tone_.forEachState(v);
  decim_.forEachState(v);
  rotary_.forEachState(v);
  output_.forEachState(v);
  // Signal buffers (the last chunk's samples).
  for (int t = 0; t < kNumTones; ++t) v.visitAll("buffer.tone", tones_->t[t], kVoiceChunk + ToneBlock::kToneRowSpare);
  for (int m = 0; m < kNumManuals; ++m) {
    for (int b = 0; b < kNumBuses; ++b) {
      v.visitAll("buffer.bus", bus_[m]->b[b], kVoiceChunk);
      v.visitAll("buffer.filterOut", fout_[m]->b[b], kVoiceChunk);
    }
    for (int f = 0; f < kNumFootages; ++f) v.visitAll("buffer.pOut", pout_[m]->p[f], kVoiceChunk);
  }
  const Lines& ln = *lines_;
  for (int m = 0; m < kNumManuals; ++m) v.visitAll("buffer.m", ln.m[m], kVoiceChunk);
  for (const double* p : {ln.perc, ln.click, ln.x, ln.y, ln.t}) v.visitAll("buffer.voice", p, kVoiceChunk);
  v.visitAll("buffer.rotaryIn", ln.rin, kHostChunk);
  for (int c = 0; c < 2; ++c)
    for (const double* p : {ln.out[c], ln.wetLow[c], ln.wetHigh[c], ln.node[c]}) v.visitAll("buffer.host", p, kHostChunk);
}
#endif

}  // namespace vtx3::organ
