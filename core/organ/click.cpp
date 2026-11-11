// R-E9 key click, see click.h.
#include "organ/click.h"

#include "organ/dmath.h"

namespace vcx3::organ {

void KeyClick::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  rampLen_ = rampSamples(static_cast<double>(voiceRate));
  gateSamples_ = static_cast<int>(dmath::lround(kClickGateSeconds * static_cast<double>(voiceRate)));
}

void KeyClick::reset(const EngineParams& p) {
  remaining_ = 0;
  x_ = kClickSeed;
  kc_.reset(static_cast<double>(p.get(Param::KC)) / 127.0);
}

void KeyClick::onFrame(const EngineParams& p, const FrameCtx& ctx) {
  kc_.retarget(static_cast<double>(p.get(Param::KC)) / 127.0, rampLen_);
  if (ctx.keyDownTrigger && remaining_ == 0) remaining_ = gateSamples_;
}

void KeyClick::process(double* click, int n, const FrameCtx&) {
  constexpr double kScale = 1.0 / 8388608.0;   // 2^-23
  for (int i = 0; i < n; ++i) {
    const double g = kc_.next();
    const bool open = remaining_ > 0;
    if (open) {
      uint32_t x = x_;
      x ^= x << 13;
      x ^= x >> 17;
      x ^= x << 5;
      x_ = x;
      const double noise = static_cast<double>(x >> 8) * kScale - 1.0;
      click[i] = kClickAmpV * g * noise;
      --remaining_;
    } else {
      click[i] = 0.0;
    }
    VCX3_TRACE(probe_, test::Point::ClickGain, 0, g);
    VCX3_TRACE(probe_, test::Point::ClickGate, 0, open ? 1.0 : 0.0);
  }
}

bool KeyClick::gateOpen() const { return remaining_ > 0; }

double KeyClick::gain() const { return kc_.value(); }

uint32_t KeyClick::noiseState() const { return x_; }

}  // namespace vcx3::organ
