// Test builds (AC-E14.1): every stage can hand each of its floating-point state values (filter and summer
// states, smoothers, envelopes, shelves, rotary filters, delay lines, decimator history, ...) to a visitor, so
// a test can check that none is subnormal. Compiled only with VTX3_TEST_BUILD.
#pragma once

#if VTX3_TEST_BUILD

namespace vtx3::organ {

class StateVisitor {
public:
  virtual ~StateVisitor() = default;
  // `name` identifies the stage and field (static string), `value` is one state value.
  virtual void visit(const char* name, double value) = 0;
  void visitAll(const char* name, const double* values, int n) {
    for (int i = 0; i < n; ++i) visit(name, values[i]);
  }
};

}  // namespace vtx3::organ

#endif
