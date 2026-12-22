// Test-only interface (§9.4), compiled only into vtx3_core_test.
#include "vtx3/test_access.h"

#if VTX3_TEST_BUILD

#include <vector>

#include "src/instrument_impl.h"

namespace vtx3::test {

TestAccess::TestAccess(Instrument& instrument) : inst_(instrument) {}

void TestAccess::capture(Point p, int idx, std::size_t capacity) { inst_.impl_->probe->capture(p, idx, capacity); }

void TestAccess::captureAll(Point p, std::size_t capacity) {
  for (int i = 0; i < pointInfo(p).count; ++i) capture(p, i, capacity);
}

const std::vector<double>& TestAccess::captured(Point p, int idx) const { return inst_.impl_->probe->captured(p, idx); }

void TestAccess::clearCaptures() { inst_.impl_->probe->clearCaptures(); }

void TestAccess::inject(Point p, int idx, std::vector<double> samples) {
  inst_.impl_->probe->inject(p, idx, std::move(samples));
}

void TestAccess::clearInjections() { inst_.impl_->probe->clearInjections(); }

double TestAccess::value(Point p, int idx) const { return inst_.impl_->organ.readState(p, idx); }

int64_t TestAccess::hostPosition() const { return inst_.impl_->hostPos; }

int64_t TestAccess::framesApplied() const { return inst_.impl_->frameIndex; }

int64_t TestAccess::frameBoundary(int64_t j) const { return inst_.impl_->boundary(j); }

int TestAccess::hostRate() const { return inst_.impl_->hostRate; }

int TestAccess::voiceRate() const { return inst_.impl_->hostRate * organ::kOversample; }

bool TestAccess::keyLatched(int manual, int key) const { return inst_.impl_->keys.latched(manual, key); }

bool TestAccess::keyDown(int manual, int key) const { return inst_.impl_->keys.down(manual, key); }

int64_t TestAccess::anyKeyTriggers() const { return inst_.impl_->anyKeyTriggers; }

int64_t TestAccess::keyDownTriggers() const { return inst_.impl_->keyDownTriggers; }

int64_t TestAccess::lastAnyKeyTriggerFrame() const { return inst_.impl_->lastAnyKeyFrame; }

int64_t TestAccess::lastKeyDownTriggerFrame() const { return inst_.impl_->lastKeyDownFrame; }

void TestAccess::forceKeys(int manual, uint64_t keys, int64_t frame) {
  Instrument::Impl& m = *inst_.impl_;
  if (m.forceCount < Instrument::Impl::kMaxForces) m.forces[m.forceCount++] = {frame, manual & 1, true, keys};
}

void TestAccess::releaseForcedKeys(int manual, int64_t frame) {
  Instrument::Impl& m = *inst_.impl_;
  if (m.forceCount < Instrument::Impl::kMaxForces) m.forces[m.forceCount++] = {frame, manual & 1, false, 0};
}

bool TestAccess::postAt(const Command& c, int64_t position) {
  Instrument::Impl& m = *inst_.impl_;
  detail::Item it;
  it.pos = position;
  it.kind = detail::Item::Cmd;
  it.cmd = c;
  return m.pending.insert(it);
}

void TestAccess::renderDiscard(int64_t n, int block) {
  if (block < 1) block = 1;
  std::vector<float> l(static_cast<std::size_t>(block)), r(static_cast<std::size_t>(block));
  while (n > 0) {
    const int b = n < block ? static_cast<int>(n) : block;
    inst_.render(l.data(), r.data(), b);
    n -= b;
  }
}

void TestAccess::forEachState(const std::function<void(const char* name, double value)>& f) const {
  struct Adapter final : organ::StateVisitor {
    const std::function<void(const char*, double)>& fn;
    explicit Adapter(const std::function<void(const char*, double)>& g) : fn(g) {}
    void visit(const char* name, double value) override { fn(name, value); }
  } adapter(f);
  inst_.impl_->organ.forEachState(adapter);
}

}  // namespace vtx3::test

#endif
