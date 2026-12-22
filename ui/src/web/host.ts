// The web page around the UI (§5.6): the environment checks that replace the UI with a problem message, and the
// hand-off from the page's engine (the WASM core in an AudioWorklet) to the UI. The engine supplies the
// AudioWorkletNode's MessagePort as the transport plus the page services (start gesture, Web MIDI).

import { mountProblem, mountUi, type MountedUi } from '../app';
import { PortTransport, type PortLike, type WebServices } from '../bridge';

export interface WebEngine {
  /** The AudioWorkletNode's port; the core answers the UI's hello with the snapshot of the saved state. */
  port: PortLike;
  services: WebServices;
}

/** The web layer's engine module, served next to index.html (built into ui/public). It exports `loadEngine()`. */
export const WEB_ENGINE_MODULE = 'vtx3-web.js';

/** Raised by an engine loader when the page cannot run; its message is shown full screen. */
export class WebProblem extends Error {}

export const PROBLEM_ISOLATION =
  'VTX-3 needs to be opened from http://localhost:5173 (cross-origin isolation is off). Start it with npm run web.';
export const PROBLEM_WORKLET =
  'VTX-3 needs a browser with AudioWorklet support. Open it in current Chrome or Edge, or in Safari 17 or later.';
export const PROBLEM_WASM =
  'VTX-3 could not load its audio engine (WebAssembly). Run web/build.sh, then start the page again with npm run web.';

/** The first §5.6 problem that applies to this page, or null. */
export function environmentProblem(w: {
  crossOriginIsolated?: boolean;
  AudioWorkletNode?: unknown;
  WebAssembly?: unknown;
}): string | null {
  if (!w.crossOriginIsolated) return PROBLEM_ISOLATION;
  if (typeof w.AudioWorkletNode !== 'function') return PROBLEM_WORKLET;
  if (typeof w.WebAssembly !== 'object' || w.WebAssembly === null) return PROBLEM_WASM;
  return null;
}

export async function startWeb(target: HTMLElement, loadEngine: () => Promise<WebEngine>): Promise<MountedUi | null> {
  const problem = environmentProblem(window as unknown as Parameters<typeof environmentProblem>[0]);
  if (problem) {
    mountProblem(target, problem);
    return null;
  }
  let engine: WebEngine;
  try {
    engine = await loadEngine();
  } catch (e) {
    mountProblem(target, e instanceof WebProblem ? e.message : PROBLEM_WASM);
    return null;
  }
  return mountUi(target, { platform: 'web', transport: new PortTransport(engine.port), web: engine.services });
}
