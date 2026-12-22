// Capture and injection points of the test-only interface (§9.4), used inside the signal chain.
//   VTX3_SIGNAL(probe, Point::X, idx, data, n)  organ glue, after a stage wrote `data`: injection replaces
//                                               the n samples (if armed), then capture records them.
//   VTX3_TRACE(probe, Point::X, idx, value)     inside a stage, once per sample, for state points
//                                               (smoothed gains, envelope, gate, rotor rate/phase, delay).
// Both compile to nothing unless VTX3_TEST_BUILD. Every stage derives from StageBase to receive the probe.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "vtx3/test_access.h"

namespace vtx3::organ {

class Probe;

struct StageBase {
  Probe* probe_ = nullptr;
  void attachProbe(Probe* p) { probe_ = p; }
};

#if VTX3_TEST_BUILD

class Probe {
public:
  Probe();

  // Arming (test thread, outside render; may allocate).
  void capture(test::Point p, int idx, std::size_t capacity);
  void inject(test::Point p, int idx, std::vector<double> samples);
  void clearCaptures();
  void clearInjections();
  const std::vector<double>& captured(test::Point p, int idx) const;
  double last(test::Point p, int idx) const;
  bool valid(test::Point p, int idx) const;

  // Render time (allocation-free).
  void signal(test::Point p, int idx, double* data, int n) {
    Slot& s = slots_[flat(p, idx)];
    if (s.injecting) {
      for (int i = 0; i < n; ++i) data[i] = s.injPos < s.inj.size() ? s.inj[s.injPos++] : 0.0;
    }
    if (s.capturing) {
      for (int i = 0; i < n && s.cap.size() < s.capLimit; ++i) s.cap.push_back(data[i]);
    }
    if (n > 0) s.last = data[n - 1];
  }
  void trace(test::Point p, int idx, double v) {
    Slot& s = slots_[flat(p, idx)];
    if (s.capturing && s.cap.size() < s.capLimit) s.cap.push_back(v);
    s.last = v;
  }

private:
  struct Slot {
    std::vector<double> cap;
    std::size_t capLimit = 0;
    bool capturing = false;
    std::vector<double> inj;
    std::size_t injPos = 0;
    bool injecting = false;
    double last = 0.0;
  };
  int flat(test::Point p, int idx) const { return off_[static_cast<int>(p)] + idx; }
  std::array<int, test::kNumPoints + 1> off_{};
  std::vector<Slot> slots_;
};

#define VTX3_SIGNAL(probe, point, idx, data, n) \
  do { if (probe) (probe)->signal((point), (idx), (data), (n)); } while (0)
#define VTX3_TRACE(probe, point, idx, value) \
  do { if (probe) (probe)->trace((point), (idx), (value)); } while (0)

#else

#define VTX3_SIGNAL(probe, point, idx, data, n) do { } while (0)
#define VTX3_TRACE(probe, point, idx, value) do { } while (0)

#endif

}  // namespace vtx3::organ
