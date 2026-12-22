import { describe, expect, it } from 'vitest';
import { PROBLEM_ISOLATION, PROBLEM_WASM, PROBLEM_WORKLET, environmentProblem } from '../src/web/host';

describe('§5.6 web fallback states', () => {
  const ok = { crossOriginIsolated: true, AudioWorkletNode: function AudioWorkletNode() {}, WebAssembly: {} };

  it('a fully capable page has no problem', () => {
    expect(environmentProblem(ok)).toBeNull();
  });

  it('not cross-origin isolated names localhost:5173 and the isolation', () => {
    expect(environmentProblem({ ...ok, crossOriginIsolated: false })).toBe(PROBLEM_ISOLATION);
    expect(PROBLEM_ISOLATION).toContain('http://localhost:5173 (cross-origin isolation is off)');
  });

  it('no AudioWorklet, then no WebAssembly', () => {
    expect(environmentProblem({ ...ok, AudioWorkletNode: undefined })).toBe(PROBLEM_WORKLET);
    expect(environmentProblem({ ...ok, WebAssembly: undefined })).toBe(PROBLEM_WASM);
  });

  it('isolation is reported first', () => {
    expect(environmentProblem({})).toBe(PROBLEM_ISOLATION);
  });
});
