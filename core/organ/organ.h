// The signal chain (foundation glue, frozen interface): tone generator -> per manual (buses -> fixed filters
// [-> gentle top filters] -> footage summers -> drawbar/preset mixer) -> X = M_upper + M_lower + PERC + CLICK -> overdrive -> tone
// control -> decimator -> rotary -> volume/output. Owns every stage, the scratch buffers and the probe
// points of the test interface. Driven by the instrument (core/src/instrument.cpp): frame() at every frame
// boundary, render() for spans inside one frame.
#pragma once

#include <memory>
#include <vector>

#include "organ/blocks.h"
#include "organ/buses.h"
#include "organ/click.h"
#include "organ/decimator.h"
#include "organ/filters.h"
#include "organ/keyscan.h"
#include "organ/mixer.h"
#include "organ/output.h"
#include "organ/overdrive.h"
#include "organ/percussion.h"
#include "organ/probe.h"
#include "organ/rotary.h"
#include "organ/summers.h"
#include "organ/tone.h"
#include "organ/tonegen.h"
#include "organ/top_split.h"

namespace vtx3::organ {

class Organ {
public:
  Organ();

  // Allocates buffers and rate-dependent state for host rate f_s (not real-time).
  void prepare(int hostRate);
  // Resets every signal-path state and sets every smoother to its target (R-E14 prepare()).
  void reset(const EngineParams& p);
  // Frame boundary: tune, mode switch (Single -> Dual resets the lower manual), latched keys, stage targets
  // and triggers (ctx carries the triggers).
  void frame(const EngineParams& p, const LatchResult& keys, const FrameCtx& ctx);
  // Renders n host samples (any n >= 1) that lie inside the current frame.
  void render(float* L, float* R, int n, const FrameCtx& ctx);

  int latencySamples() const { return decim_.latencySamples(); }
  int hostRate() const { return hostRate_; }
  int voiceRate() const { return voiceRate_; }
  bool dual() const { return dual_; }
  const ToneGenerator& toneGenerator() const { return tonegen_; }

  void attachProbe(Probe* p);
  // Test interface value(): state points from the stage getters, signal points from the probe.
  double readState(test::Point p, int idx) const;
#if VTX3_TEST_BUILD
  // AC-E14.1: every floating-point state value of every stage (both manuals, rendered or not) and the
  // signal buffers between the stages.
  void forEachState(StateVisitor& v) const;
#endif

private:
  void renderChunk(float* L, float* R, int h, const FrameCtx& ctx);

  int hostRate_ = 48000;
  int voiceRate_ = 192000;
  bool dual_ = false;
  Probe* probe_ = nullptr;

  ToneGenerator tonegen_;
  HarpBuses buses_[kNumManuals];
  FixedFilterBank filters_[kNumManuals];
  TopSplit topSplit_[kNumManuals];
  FootageSummers summers_[kNumManuals];
  ManualMixer mixers_[kNumManuals];
  Percussion perc_;
  KeyClick click_;
  Overdrive overdrive_;
  ToneControl tone_;
  Decimator decim_;
  Rotary rotary_;
  OutputStage output_;

  // Scratch (allocated once in the constructor; never during render).
  std::unique_ptr<ToneBlock> tones_;
  std::unique_ptr<BusBlock> bus_[kNumManuals];
  std::unique_ptr<BusBlock> fout_[kNumManuals];
  std::unique_ptr<FootageBlock> pout_[kNumManuals];
  struct Lines {
    double m[kNumManuals][kVoiceChunk];
    double perc[kVoiceChunk], click[kVoiceChunk], x[kVoiceChunk], y[kVoiceChunk], t[kVoiceChunk];
    double rin[kHostChunk];
    double out[2][kHostChunk], wetLow[2][kHostChunk], wetHigh[2][kHostChunk], node[2][kHostChunk];
    float rScratch[kHostChunk];
  };
  std::unique_ptr<Lines> lines_;
};

}  // namespace vtx3::organ
