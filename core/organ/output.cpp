// R-E12 volume and output, see output.h.
#include "organ/output.h"

namespace vcx3::organ {

namespace {
double knobGain(int v) { return static_cast<double>(v) / 127.0; }

float engineOut(double node) {
  double v = node * kOutputPerVolt;
  if (v > kOutputClip) v = kOutputClip;
  if (v < -kOutputClip) v = -kOutputClip;
  return static_cast<float>(v);
}
}  // namespace

void OutputStage::prepare(int hostRate) {
  hostRate_ = hostRate;
  rampLen_ = rampSamples(static_cast<double>(hostRate));
}

void OutputStage::reset(const EngineParams& p) {
  volume_.reset(knobGain(p.get(Param::Volume)));
  expression_.reset(knobGain(p.get(Param::Expression)));
}

void OutputStage::onFrame(const EngineParams& p, const FrameCtx&) {
  volume_.retarget(knobGain(p.get(Param::Volume)), rampLen_);
  expression_.retarget(knobGain(p.get(Param::Expression)), rampLen_);
}

void OutputStage::process(const double* const out[2], double* const node[2], float* L, float* R, int n,
                          const FrameCtx&) {
  for (int i = 0; i < n; ++i) {
    const double v = volume_.next();
    const double e = expression_.next();
    VCX3_TRACE(probe_, test::Point::VolumeGain, 0, v);
    VCX3_TRACE(probe_, test::Point::ExpressionGain, 0, e);
    const double g = v * (e * e);   // (volume/127) x (expression/127)^2
    node[0][i] = out[0][i] * g;
    node[1][i] = out[1][i] * g;
    L[i] = engineOut(node[0][i]);
    R[i] = engineOut(node[1][i]);
  }
}

double OutputStage::volumeGain() const { return volume_.value(); }

double OutputStage::expressionGain() const { return expression_.value(); }

}  // namespace vcx3::organ
