// @ts-check
// Test build of the page module (SPEC §10), served in place of ui/public/vcx3-web.js only by
// `npm run web -- --test` (web/serve.mjs). It installs the Web MIDI double and the AnalyserNode tap, then runs
// the production engine unchanged (./vcx3-web-engine.js resolves to ui/public/vcx3-web-engine.js).
// A test configures it before the page loads with page.addInitScript(() => { window.__vcx3TestConfig = {...} }).
import { loadEngine as loadProductionEngine } from './vcx3-web-engine.js';
import { installAnalyserTap } from './vcx3-test-audio.js';
import { installMidiDouble } from './vcx3-test-midi.js';

export async function loadEngine() {
  const g = /** @type {{ __vcx3TestConfig?: { midi?: import('./vcx3-test-midi.js').MidiDoubleConfig }, __vcx3Test?: unknown }} */ (
    /** @type {unknown} */ (globalThis)
  );
  const config = g.__vcx3TestConfig ?? {};
  g.__vcx3Test = { midi: installMidiDouble(config.midi), audio: installAnalyserTap() };
  return loadProductionEngine();
}
