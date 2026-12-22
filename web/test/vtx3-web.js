// @ts-check
// Test build of the page module (SPEC §10), served in place of ui/public/vtx3-web.js only by
// `npm run web -- --test` (web/serve.mjs). It installs the Web MIDI double and the AnalyserNode tap, then runs
// the production engine unchanged (./vtx3-web-engine.js resolves to ui/public/vtx3-web-engine.js).
// A test configures it before the page loads with page.addInitScript(() => { window.__vtx3TestConfig = {...} }).
import { loadEngine as loadProductionEngine } from './vtx3-web-engine.js';
import { installAnalyserTap } from './vtx3-test-audio.js';
import { installMidiDouble } from './vtx3-test-midi.js';

export async function loadEngine() {
  const g = /** @type {{ __vtx3TestConfig?: { midi?: import('./vtx3-test-midi.js').MidiDoubleConfig }, __vtx3Test?: unknown }} */ (
    /** @type {unknown} */ (globalThis)
  );
  const config = g.__vtx3TestConfig ?? {};
  g.__vtx3Test = { midi: installMidiDouble(config.midi), audio: installAnalyserTap() };
  return loadProductionEngine();
}
