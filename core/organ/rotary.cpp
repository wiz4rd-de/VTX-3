// R-E11 rotary effect, see rotary.h.
#include "organ/rotary.h"

#include "organ/dmath.h"

namespace vcx3::organ {

namespace {

constexpr double kBbdHalfStages = kBbdStages / 2;    // d = 256 / f_bbd
constexpr double kMaxDepth = 2.0;                    // depth trims are at most 200 %
constexpr double kFc[2] = {kRotLowFcHz, kRotHighFcHz};
constexpr double kM[2] = {kRotLowM, kRotHighM};

inline double triangle(double phi) { return 1.0 - 4.0 * dmath::fabs(phi - 0.5); }

}  // namespace

void Rotary::prepare(int hostRate) {
  hostRate_ = hostRate;
  fs_ = static_cast<double>(hostRate);
  invFs_ = 1.0 / fs_;
  rate_[0].setTimeConstant(kRotTauLowS, fs_);
  rate_[1].setTimeConstant(kRotTauHighS, fs_);
  mix_.setTimeConstant(kRotOnTauS, fs_);

  lowPre_ = b::lowPass2(kRotLowPreLpHz, kRotLowPreLpQ, fs_);
  highHp_ = b::highPass1(kRotHighHpHz, fs_);
  highPre_ = b::lowPass2(kRotHighPreLpHz, kRotHighPreLpQ, fs_);
  for (int c = 0; c < 2; ++c) {
    lowPost_[c] = b::lowPass2(kRotLowPostLpHz, kRotLowPostLpQ, fs_);
    highPostA_[c] = b::lowPass2(kRotHighPostLpHz, kRotHighPostLpQ, fs_);
    highPostB_[c] = b::lowPass2(kRotHighPostLpHz, kRotHighPostLpQ, fs_);
  }
  // Longest delay of either rotor: tri = -1 at 200 % depth. Both lines get the same capacity.
  double longest = 0.0;
  for (int r = 0; r < 2; ++r) {
    const double d = kBbdHalfStages / (kFc[r] * (1.0 - kM[r] * kMaxDepth)) * fs_;
    if (d > longest) longest = d;
  }
  for (int r = 0; r < 2; ++r) line_[r].allocate(longest);
  maxDelaySamples_ = longest;
}

void Rotary::applyParams(const EngineParams& p) {
  const bool fast = p.get(Param::RF) == 1;
  rate_[0].setTarget(fast ? kRotFastLowHz : p.get(Param::TrimSlowLow) / 100.0);
  rate_[1].setTarget(fast ? kRotFastHighHz : p.get(Param::TrimSlowHigh) / 100.0);
  depth_[0] = p.get(Param::TrimDepthLow) / 100.0;
  depth_[1] = p.get(Param::TrimDepthHigh) / 100.0;
  am_ = p.get(Param::TrimAmDepth) / 100.0;
  stereo_ = p.stereo();
  mix_.setTarget(p.get(Param::RO) == 1 ? 1.0 : 0.0);
}

void Rotary::reset(const EngineParams& p) {
  applyParams(p);
  for (int r = 0; r < 2; ++r) {
    rate_[r].reset(rate_[r].target());
    phase_[r] = 0.0;
    line_[r].clear();
  }
  mix_.reset(mix_.target());
  lowPre_.clear();
  highHp_.clear();
  highPre_.clear();
  for (int c = 0; c < 2; ++c) {
    lowPost_[c].clear();
    highPostA_[c].clear();
    highPostB_[c].clear();
  }
  const double tri0 = triangle(0.0);
  for (int r = 0; r < 2; ++r) {
    delay_[r][0] = bbdDelay(r, tri0);
    delay_[r][1] = bbdDelay(r, -tri0);
  }
}

void Rotary::onFrame(const EngineParams& p, const FrameCtx&) { applyParams(p); }

double Rotary::bbdDelay(int rotor, double tri) const {
  return kBbdHalfStages / (kFc[rotor] * (1.0 + kM[rotor] * depth_[rotor] * tri));
}

void Rotary::process(const double* in, const RotaryIo& io, int n, const FrameCtx& ctx) {
  const double dn = ctx.denorm;
  for (int i = 0; i < n; ++i) {
    const double x = in[i];
    const double v0 = rate_[0].next(dn);
    const double v1 = rate_[1].next(dn);
    const double triLow = triangle(phase_[0]);
    const double triHigh = triangle(phase_[1]);
    VCX3_TRACE(probe_, test::Point::RotorRate, 0, v0);
    VCX3_TRACE(probe_, test::Point::RotorRate, 1, v1);
    VCX3_TRACE(probe_, test::Point::RotorPhase, 0, phase_[0]);
    VCX3_TRACE(probe_, test::Point::RotorPhase, 1, phase_[1]);

    // Delays of the left (tri) and right (-tri) delay lines.
    delay_[0][0] = bbdDelay(0, triLow);
    delay_[0][1] = bbdDelay(0, -triLow);
    delay_[1][0] = bbdDelay(1, triHigh);
    delay_[1][1] = bbdDelay(1, -triHigh);
    VCX3_TRACE(probe_, test::Point::BbdDelay, 0, delay_[0][0]);
    VCX3_TRACE(probe_, test::Point::BbdDelay, 1, delay_[0][1]);
    VCX3_TRACE(probe_, test::Point::BbdDelay, 2, delay_[1][0]);
    VCX3_TRACE(probe_, test::Point::BbdDelay, 3, delay_[1][1]);

    // Shared input filters feed both delay-line pairs.
    line_[0].write(lowPre_.process(x, dn));
    line_[1].write(highPre_.process(highHp_.process(x, dn), dn));

    double rot[2];
    for (int c = 0; c < 2; ++c) {
      double dl = delay_[0][c] * fs_;
      double dh = delay_[1][c] * fs_;
      if (dl > maxDelaySamples_) dl = maxDelaySamples_;
      if (dh > maxDelaySamples_) dh = maxDelaySamples_;
      const double wl = lowPost_[c].process(line_[0].read(dl), dn);
      const double hb = highPostB_[c].process(highPostA_[c].process(line_[1].read(dh), dn), dn);
      const double tri = c == 0 ? triHigh : -triHigh;
      const double wh = hb * (1.0 - am_ * (1.0 - tri) / 2.0);
      io.wetLow[c][i] = wl;
      io.wetHigh[c][i] = wh;
      rot[c] = kRotMixDry * x + kRotMixLow * wl + kRotMixHigh * wh;
    }

    const double r = mix_.next(dn);
    VCX3_TRACE(probe_, test::Point::RotaryMix, 0, r);
    // With RO off and r settled (exactly 0) both channels carry the input exactly.
    const double outL = r == 0.0 ? x : (1.0 - r) * x + r * rot[0];
    io.out[0][i] = outL;
    io.out[1][i] = stereo_ ? (r == 0.0 ? x : (1.0 - r) * x + r * rot[1]) : outL;

    for (int k = 0; k < 2; ++k) {
      phase_[k] += (k == 0 ? v0 : v1) * invFs_;
      if (phase_[k] >= 1.0) phase_[k] -= 1.0;
    }
  }
}

double Rotary::rate(int rotor) const { return rate_[rotor & 1].value(); }

double Rotary::phase(int rotor) const { return phase_[rotor & 1]; }

double Rotary::delay(int rotor, int channel) const { return delay_[rotor & 1][channel & 1]; }

double Rotary::mix() const { return mix_.value(); }

}  // namespace vcx3::organ
