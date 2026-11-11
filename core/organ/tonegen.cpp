// R-E2 tone generator, see tonegen.h for the method.
#include "organ/tonegen.h"

#include <cstring>

#include "organ/dmath.h"

namespace vcx3::organ {

namespace {

constexpr double kFixedOne = 4294967296.0;   // 2^32

// Cubic B-spline BLEP residual R(x) = S(x) - H(x) at the four samples around an edge, where u = m - tau is
// the position of the first new-level sample m relative to the edge time tau (u in [0, 1)).
//   m-2: x = u-2,  m-1: x = u-1,  m: x = u,  m+1: x = u+1
// S is the integral of the centred cubic B-spline (support [-2, 2]); H the unit step (H(0) = 1).
inline void blepResidual(double u, double r[4]) {
  const double v = u - 1.0;                   // in [-1, 0)
  const double w = 1.0 - u;                   // in (0, 1]
  const double u2 = u * u, v2 = v * v, w2 = w * w;
  r[0] = (u2 * u2) / 24.0;                                            // S(u-2) = u^4/24
  r[1] = 0.5 + (2.0 / 3.0) * v - (v2 * v) / 3.0 - (v2 * v2) / 8.0;    // S(u-1)
  r[2] = -(0.5 - (2.0 / 3.0) * u + (u2 * u) / 3.0 - (u2 * u2) / 8.0); // S(u) - 1 = -S(-u)
  r[3] = -(w2 * w2) / 24.0;                                           // S(u+1) - 1 = -(1-u)^4/24
}

}  // namespace

void ToneGenerator::prepare(int voiceRate) {
  voiceRate_ = voiceRate;
  setTune(tune_);
  reset();
}

void ToneGenerator::setTune(int tune) {
  tune_ = tune < 0 ? 0 : (tune > 127 ? 127 : tune);
  const double cents = (tune_ - kTuneCentre) * (kTuneRangeCents / 64.0);
  clockHz_ = kMasterClockHz * dmath::exp2(cents / 1200.0);
  delta_ = static_cast<uint64_t>(dmath::lround(clockHz_ / static_cast<double>(voiceRate_) * kFixedOne));
}

void ToneGenerator::reset() {
  for (int k = 0; k < 12; ++k) {
    Top& t = top_[k];
    const int64_t n = kTopOctaveDivisors[k];
    t.wrap = n * static_cast<int64_t>(4294967296LL);
    t.fall = static_cast<int64_t>(dmath::lround(static_cast<double>(n) * kTosDuty * kFixedOne));
    t.count = -static_cast<int64_t>(delta_);   // the first sample has counter 0: start of the high phase
    t.high = true;
    t.tone = kTopOctaveFirstTone + k;
    t.stages = (k == 11) ? kChainStagesC : kChainStagesOther;
    t.chain = static_cast<uint16_t>((1u << t.stages) - 1u);   // every stage high
  }
  for (int t = 0; t < kNumTones; ++t) {
    level_[t] = 1;
    dc_[t] = (t >= kTopOctaveFirstTone) ? (2.0 * kTosDuty - 1.0) : 0.0;
    hist_[t][0] = hist_[t][1] = 1.0;
    spill_[t][0] = spill_[t][1] = 0.0;
    edgeCount_[t] = 0;
  }
}

double ToneGenerator::frequency(int tone) const {
  if (tone < 0 || tone >= kNumTones) return 0.0;
  const int k = ((tone - 1) % 12 + 12) % 12;       // top-octave tone 85 + k heads the chain of `tone`
  const int stages = (kTopOctaveFirstTone + k - tone) / 12;
  return clockHz_ / kTopOctaveDivisors[k] / static_cast<double>(1 << stages);
}

void ToneGenerator::addEdge(int tone, int sample, double u, double delta) {
  int& c = edgeCount_[tone];
  if (c < kMaxEdges) {
    edges_[tone][c].sample = sample;
    edges_[tone][c].u = u;
    edges_[tone][c].delta = delta;
    ++c;
  }
}

void ToneGenerator::render(ToneBlock& out, int n) {
  for (int t = 0; t < kNumTones; ++t) edgeCount_[t] = 0;

  // 1. Edges: integer counters per top-octave tone, ripple through the divider chain on falling edges.
  const int64_t d = static_cast<int64_t>(delta_);
  const double dInv = 1.0 / static_cast<double>(delta_);
  for (int k = 0; k < 12; ++k) {
    Top& tp = top_[k];
    for (int i = 0; i < n; ++i) {
      tp.count += d;
      if (tp.high) {
        if (tp.count >= tp.fall) {
          const double u = static_cast<double>(tp.count - tp.fall) * dInv;
          tp.high = false;
          addEdge(tp.tone, i, u, -2.0);
          // Divider stage s toggles on each falling edge of stage s-1 (stage 0 = the top tone).
          for (int s = 0; s < tp.stages; ++s) {
            const uint16_t bit = static_cast<uint16_t>(1u << s);
            const bool wasHigh = (tp.chain & bit) != 0;
            tp.chain = static_cast<uint16_t>(tp.chain ^ bit);
            addEdge(tp.tone - 12 * (s + 1), i, u, wasHigh ? -2.0 : 2.0);
            if (!wasHigh) break;   // a rising stage does not clock the next one
          }
        }
      } else if (tp.count >= tp.wrap) {
        tp.count -= tp.wrap;
        const double u = static_cast<double>(tp.count) * dInv;
        tp.high = true;
        addEdge(tp.tone, i, u, 2.0);
      }
    }
  }

  // 2. Per tone: naive levels + BLEP residuals in a work buffer covering internal samples s0-2 .. s0+n+1;
  //    the output is delayed by kDelaySamples.
  double w[kVoiceChunk + 4];
  double r[4];
  for (int t = 0; t < kNumTones; ++t) {
    w[0] = hist_[t][0];
    w[1] = hist_[t][1];
    double lv = static_cast<double>(level_[t]);
    const int ec = edgeCount_[t];
    int e = 0;
    for (int i = 0; i < n; ++i) {
      while (e < ec && edges_[t][e].sample == i) {
        lv += edges_[t][e].delta;
        ++e;
      }
      w[2 + i] = lv;
    }
    level_[t] = static_cast<int8_t>(lv);
    w[n + 2] = 0.0;
    w[n + 3] = 0.0;
    w[2] += spill_[t][0];
    w[3] += spill_[t][1];
    for (int j = 0; j < ec; ++j) {
      const Edge& ed = edges_[t][j];
      blepResidual(ed.u, r);
      double* p = w + ed.sample;   // w[m] <-> internal sample m-2
      p[0] += ed.delta * r[0];
      p[1] += ed.delta * r[1];
      p[2] += ed.delta * r[2];
      p[3] += ed.delta * r[3];
    }
    double* o = out.t[t];
    const double dc = dc_[t];
    if (dc == 0.0) {
      std::memcpy(o, w, sizeof(double) * static_cast<std::size_t>(n));
    } else {
      for (int i = 0; i < n; ++i) o[i] = w[i] - dc;
    }
    hist_[t][0] = w[n];
    hist_[t][1] = w[n + 1];
    spill_[t][0] = w[n + 2];
    spill_[t][1] = w[n + 3];
  }
}

}  // namespace vcx3::organ
