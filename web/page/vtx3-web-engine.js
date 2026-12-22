// @ts-check
// The web page's engine (§5.6, §15.2, F-1, F-7, R-D3): loads the WASM core (web/worklet.cpp, emscripten Wasm
// Audio Worklet module in shared memory), creates the AudioContext, restores the saved state from IndexedDB,
// and hands the UI a MessagePort that carries the bridge protocol (docs/ARCHITECTURE.md §12).
//
// Threads: the core's Instrument and its bridge codec live on this (main) thread; the audio worklet thread only
// renders. The page sits in front of the core: UI messages go to the bridge, except `midi_enable`, which the
// page answers itself together with `midi_inputs` (Web MIDI is a page service).
//
// Before the first gesture the core already runs here without audio (Instrument::idle applies every command),
// so the UI's `hello` is answered with the snapshot of the saved state; the AudioContext stays suspended and
// the UI keeps every LED dark until the start gesture, which resumes the context and requests Web MIDI.

import createVtx3Core from './vtx3-core.js';
import { WebMidi } from './vtx3-web-midi.js';
import { KEY_DEVICES, KEY_STATE, SaveSchedule, openStore, reasonOf, write } from './vtx3-web-store.js';

const STATUS_NOT_SAVED = 0; // "Changes will not be saved in this browser." (F-7)
const STATUS_NO_AUDIO = 1; // "No audio output available." (§5.6)
const TICK_MS = 1000 / 60; // events reach the UI at up to 60 Hz (R-S3)
const AUDIO_START_TIMEOUT_MS = 3000; // a context that is not running by then failed to start
const MIDI_LATENCY_FRAMES = 128; // MIDI is scheduled one render quantum ahead, keeping its relative timing
const NO_CONTEXT_RATE = 48000;

/**
 * The module the factory resolves to (the parts used here).
 * @typedef {object} Core
 * @property {Uint8Array} HEAPU8
 * @property {(s: string) => number} lengthBytesUTF8
 * @property {(s: string, ptr: number, max: number) => void} stringToUTF8
 * @property {(n: number) => number} _malloc
 * @property {(p: number) => void} _free
 * @property {(o: AudioContext) => number} emscriptenRegisterAudioObject
 * @property {(rate: number) => number} _vtx3_web_init
 * @property {() => number} _vtx3_web_state_data
 * @property {() => number} _vtx3_web_state_capacity
 * @property {(size: number) => number} _vtx3_web_load_state
 * @property {() => number} _vtx3_web_save_state
 * @property {(ptr: number, len: number) => void} _vtx3_web_ui_message
 * @property {() => number} _vtx3_web_tick
 * @property {(audioRunning: number) => void} _vtx3_web_release_midi_keys
 * @property {(kind: number, active: number) => void} _vtx3_web_set_status
 * @property {(ptr: number, len: number) => void} _vtx3_web_save_failed
 * @property {() => number} _vtx3_web_midi_data
 * @property {() => number} _vtx3_web_midi_capacity
 * @property {(frame: number, len: number) => number} _vtx3_web_midi
 * @property {(context: number) => void} _vtx3_web_start_audio
 */

/**
 * The AudioContext at the browser's default rate, or at 48 kHz when that is outside 44.1–192 kHz (R-E1). null
 * when Web Audio cannot create one (no audio output possible).
 * @param {() => boolean} started  true once the start gesture has happened
 * @returns {AudioContext | null}
 */
function createContext(started) {
  if (typeof globalThis.AudioContext !== 'function') return null;
  try {
    let ctx = new AudioContext({ latencyHint: 'interactive' });
    if (!(ctx.sampleRate >= 44100 && ctx.sampleRate <= 192000)) {
      void ctx.close();
      ctx = new AudioContext({ latencyHint: 'interactive', sampleRate: 48000 });
    }
    // Audio starts with the gesture (§5.6), also where the browser's autoplay policy would allow it earlier.
    // Watched from construction on: WebKit lets a new context run by itself a moment later, which on a slow
    // machine happens while IndexedDB is still opening, before the rest of the page is set up.
    const c = ctx;
    const hold = () => {
      if (!started() && c.state === 'running') void c.suspend();
    };
    c.addEventListener('statechange', hold);
    hold();
    return c;
  } catch {
    return null;
  }
}

/**
 * Passes a string to a core function as UTF-8 (pointer, byte length).
 * @param {Core} core
 * @param {string} s
 * @param {(ptr: number, len: number) => void} fn
 */
function withUtf8(core, s, fn) {
  const n = core.lengthBytesUTF8(s);
  const p = core._malloc(n + 1);
  try {
    core.stringToUTF8(s, p, n + 1);
    fn(p, n);
  } finally {
    core._free(p);
  }
}

/**
 * Loads the engine. Rejects when the WebAssembly module cannot be loaded (the UI then shows the §5.6 message).
 * @returns {Promise<{ port: MessagePort, services: { start(): void } }>}
 */
export async function loadEngine() {
  /** @type {string[]} UI messages (the bridge's per-tick message or batch, the page's own) since the last flush */
  const outbox = [];
  /** @type {(node: number) => void} */
  let audioReady = () => {};
  const core = /** @type {Core} */ (
    await createVtx3Core({
      vtx3Send: (/** @type {string} */ json) => outbox.push(json),
      vtx3AudioReady: (/** @type {number} */ node) => audioReady(node),
    })
  );

  let gesture = false; // the start gesture (§5.6) has happened
  const ctx = createContext(() => gesture);
  const stored = await openStore();
  if (!core._vtx3_web_init(ctx ? ctx.sampleRate : NO_CONTEXT_RATE)) throw new Error('VTX-3 core initialisation failed');

  // F-1: the saved state (R-D3), before the UI connects. No stored blob: first-run state.
  const statePtr = core._vtx3_web_state_data();
  const stateCap = core._vtx3_web_state_capacity();
  if (stored.state) core.HEAPU8.set(stored.state.subarray(0, stateCap), statePtr);
  core._vtx3_web_load_state(stored.state ? stored.state.length : 0);

  const channel = new MessageChannel();
  const port = channel.port2;
  const flush = () => {
    if (outbox.length === 0) return;
    port.postMessage(outbox.length === 1 ? outbox[0] : `{"t":"batch","m":[${outbox.join(',')}]}`);
    outbox.length = 0;
  };
  /** @param {object} msg */
  const sendPage = (msg) => {
    outbox.push(JSON.stringify(msg));
    flush();
  };

  // --- Persistence (F-7) -------------------------------------------------------------------------------------
  const db = stored.db;
  let saveFailing = false;
  const save = () => {
    if (!db) return;
    const n = core._vtx3_web_save_state();
    const bytes = core.HEAPU8.slice(statePtr, statePtr + n); // a copy outside the shared memory
    write(db, KEY_STATE, bytes).then(
      () => {
        if (saveFailing) {
          saveFailing = false;
          core._vtx3_web_set_status(STATUS_NOT_SAVED, 0);
        }
      },
      (e) => {
        if (!saveFailing) {
          saveFailing = true;
          withUtf8(core, reasonOf(e), (p, len) => core._vtx3_web_save_failed(p, len));
          core._vtx3_web_set_status(STATUS_NOT_SAVED, 1);
        }
        // Retried with the next change, or by the final save.
        schedule.first ??= performance.now();
      },
    );
  };
  const schedule = new SaveSchedule(save);
  if (!db) core._vtx3_web_set_status(STATUS_NOT_SAVED, 1);

  const pump = () => {
    if (core._vtx3_web_tick() & 1) schedule.changed();
    flush();
  };
  setInterval(pump, TICK_MS);
  const finalSave = () => {
    pump();
    schedule.flush();
  };
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'hidden') finalSave();
  });
  window.addEventListener('pagehide', finalSave);
  // Also when leaving starts: WebKit drops an IndexedDB write begun in pagehide when the page reloads or
  // closes, but completes one begun in beforeunload (no prompt: returnValue is never set).
  window.addEventListener('beforeunload', finalSave);

  // --- Audio ---------------------------------------------------------------------------------------------------
  let audioFailed = ctx === null;
  let startTimedOut = false;
  let noAudioShown = false;
  const updateAudioStatus = () => {
    if (!gesture) return; // before the gesture createContext keeps the context suspended
    const running = !audioFailed && ctx !== null && ctx.state === 'running';
    const show = audioFailed || (!running && startTimedOut);
    if (show !== noAudioShown) {
      noAudioShown = show;
      core._vtx3_web_set_status(STATUS_NO_AUDIO, show ? 1 : 0);
    }
  };
  if (ctx) {
    audioReady = (node) => {
      if (!node) {
        audioFailed = true;
        updateAudioStatus();
      }
    };
    ctx.addEventListener('statechange', updateAudioStatus);
    core._vtx3_web_start_audio(core.emscriptenRegisterAudioObject(ctx));
  }
  const audioRunning = () => !audioFailed && ctx !== null && ctx.state === 'running';
  const startAudio = () => {
    gesture = true;
    if (ctx && !audioFailed) {
      try {
        ctx.resume().then(updateAudioStatus, () => {
          audioFailed = true;
          updateAudioStatus();
        });
      } catch {
        audioFailed = true;
      }
      setTimeout(() => {
        startTimedOut = true;
        updateAudioStatus();
      }, AUDIO_START_TIMEOUT_MS);
    }
    updateAudioStatus();
  };

  // --- Web MIDI ------------------------------------------------------------------------------------------------
  const midiPtr = core._vtx3_web_midi_data();
  const midiCap = core._vtx3_web_midi_capacity();
  const midi = new WebMidi(stored.devices, {
    report: (available, inputs) => sendPage({ t: 'midi_inputs', available, inputs }),
    message: (bytes, timeStamp) => {
      // Without a running context nothing renders, so nothing could consume the bytes.
      if (!ctx || !audioRunning()) return;
      const rate = ctx.sampleRate;
      const nowMs = performance.now();
      const age = timeStamp > 0 && timeStamp <= nowMs ? nowMs - timeStamp : 0;
      const frame = Math.round(ctx.currentTime * rate) + MIDI_LATENCY_FRAMES - Math.round((age * rate) / 1000);
      const len = Math.min(bytes.length, midiCap);
      core.HEAPU8.set(bytes.subarray(0, len), midiPtr);
      core._vtx3_web_midi(frame, len);
    },
    releaseKeys: () => core._vtx3_web_release_midi_keys(audioRunning() ? 1 : 0),
    saveUnchecked: (ids) => {
      if (db) write(db, KEY_DEVICES, ids).catch(() => {});
    },
  });

  // --- UI messages -------------------------------------------------------------------------------------------
  port.onmessage = (e) => {
    const json = e.data;
    if (typeof json !== 'string') return;
    /** @type {unknown} */
    let msg;
    try {
      msg = JSON.parse(json);
    } catch {
      return;
    }
    if (msg && typeof msg === 'object' && 't' in msg && msg.t === 'midi_enable') {
      const m = /** @type {{ id?: unknown, enabled?: unknown }} */ (msg);
      if (typeof m.id === 'string' && typeof m.enabled === 'boolean') midi.setEnabled(m.id, m.enabled);
      return;
    }
    withUtf8(core, json, (p, len) => core._vtx3_web_ui_message(p, len));
  };

  let started = false;
  return {
    port: channel.port1,
    services: {
      // Runs inside the dismissing click or key-down (§5.6), so resume() counts as user-activated.
      start() {
        if (started) return;
        started = true;
        startAudio();
        void midi.request();
      },
    },
  };
}
