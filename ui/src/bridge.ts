// All host communication of the UI. A Transport carries protocol messages (protocol.ts) between the UI and its
// host: JUCE's native integration on desktop, the AudioWorkletNode's MessagePort on the web. The Bridge implements
// UiActions by sending messages and writes the Store only from messages it receives (R-S3).

import type { UiActions } from './actions';
import type { MidiInput, Store } from './store.svelte';
import type { HostMessage, UiMessage } from './protocol';
import { base64ToBytes, bytesToBase64, decode } from './protocol';
import { SELECTOR_CHOICES } from './model';

/** A bidirectional message channel. Messages are plain JSON-compatible objects. */
export interface Transport {
  send(msg: object): void;
  /** Registers the handler for incoming messages; returns a function that removes it. */
  listen(handler: (msg: unknown) => void): () => void;
}

/** The parts of JUCE's WebBrowserComponent native integration (`window.__JUCE__.backend`) that are used. */
export interface JuceBackend {
  addEventListener(eventId: string, fn: (payload: unknown) => void): unknown;
  removeEventListener(token: unknown): void;
  emitEvent(eventId: string, payload: unknown): void;
}

export interface JuceGlobal {
  backend: JuceBackend;
  initialisationData?: Record<string, unknown>;
}

declare global {
  interface Window {
    __JUCE__?: JuceGlobal;
  }
}

/**
 * Desktop transport (standalone and plugin editor): JUCE native-integration events. The native side registers a
 * listener for `toNative` with `WebBrowserComponent::Options::withEventListener` and sends with
 * `emitEventIfBrowserIsVisible(toUi, …)`.
 */
export class JuceTransport implements Transport {
  constructor(
    private readonly backend: JuceBackend,
    private readonly toNative: string,
    private readonly toUi: string,
  ) {}

  send(msg: object): void {
    this.backend.emitEvent(this.toNative, msg);
  }

  listen(handler: (msg: unknown) => void): () => void {
    const token = this.backend.addEventListener(this.toUi, (payload) => handler(payload));
    return () => this.backend.removeEventListener(token);
  }
}

/** The MessagePort surface used (an AudioWorkletNode's `port`, or one end of a MessageChannel). */
export interface PortLike {
  postMessage(msg: unknown): void;
  addEventListener(type: 'message', fn: (e: MessageEvent) => void): void;
  removeEventListener(type: 'message', fn: (e: MessageEvent) => void): void;
  start?(): void;
}

/** Web transport: the MessagePort supplied by the web layer (the engine runs as WASM in an AudioWorklet). */
export class PortTransport implements Transport {
  constructor(private readonly port: PortLike) {}

  send(msg: object): void {
    this.port.postMessage(msg);
  }

  listen(handler: (msg: unknown) => void): () => void {
    const fn = (e: MessageEvent) => handler(e.data);
    this.port.addEventListener('message', fn);
    this.port.start?.();
    return () => this.port.removeEventListener('message', fn);
  }
}

// ---------------------------------------------------------------------------------------------------------------

/** Web-only services of the page that hosts the worklet (§5.5 device section, §5.6 start gesture). */
export interface WebServices {
  /** The first user gesture: start audio and request Web MIDI. */
  start(): void;
  /** Web MIDI availability and inputs; called on subscribe and on every change (plug, unplug, toggle). */
  onMidi(fn: (available: boolean, inputs: MidiInput[]) => void): () => void;
  setMidiInput(id: string, enabled: boolean): void;
}

export type Platform = 'desktop' | 'web';

/** Largest file the core accepts (§4.5); one byte more is enough for it to reject a larger file. */
const MAX_FILE_BYTES = 1024 * 1024;

export class Bridge implements UiActions {
  private unlisten: (() => void) | null = null;
  private unMidi: (() => void) | null = null;

  constructor(
    private readonly st: Store,
    private readonly transport: Transport,
    private readonly platform: Platform,
    private readonly web?: WebServices,
  ) {}

  /** Starts listening and asks for the snapshot (R-S3: the UI shows nothing before it arrives). */
  connect(): void {
    this.unlisten = this.transport.listen((raw) => {
      const msg = decode(raw);
      if (msg) this.apply(msg);
    });
    if (this.web) this.unMidi = this.web.onMidi((available, inputs) => this.st.setMidi(available, inputs));
    this.send({ t: 'hello' });
  }

  disconnect(): void {
    this.unlisten?.();
    this.unMidi?.();
    this.unlisten = this.unMidi = null;
  }

  private send(msg: UiMessage): void {
    this.transport.send(msg);
  }

  /** Applies one message from the core. Incremental changes before the first snapshot are dropped. */
  apply(msg: HostMessage): void {
    const st = this.st;
    if (msg.t === 'snapshot') {
      const values: Record<string, number> = {};
      const displays: Record<string, string> = {};
      const shown: Record<string, string> = {};
      for (const p of msg.params) {
        values[p.k] = p.v;
        this.collectStrings(p, displays, shown);
      }
      st.applySnapshot({
        build: msg.platform,
        values,
        displays,
        shown,
        slot: msg.slot,
        name: msg.name,
        edited: msg.edited,
        names: msg.names,
        notice: msg.notice ?? null,
        status: Object.fromEntries((msg.status ?? []).map((s) => [s.kind, s.s])),
      });
      return;
    }
    if (!st.connected) return;
    switch (msg.t) {
      case 'param': {
        const displays: Record<string, string> = {};
        const shown: Record<string, string> = {};
        this.collectStrings(msg, displays, shown);
        for (const [k, d] of Object.entries(displays)) st.setDisplay(k, d);
        for (const [k, d] of Object.entries(shown)) st.setShown(k, d);
        st.setValue(msg.k, msg.v);
        break;
      }
      case 'edited':
        st.setPanel({ edited: msg.v });
        break;
      case 'slot':
        st.setPanel({ slot: msg.v });
        break;
      case 'name':
        st.setPanel({ name: msg.s });
        break;
      case 'slot_name':
        st.setSlotName(msg.slot, msg.s);
        break;
      case 'notice':
        st.showNotice(msg.s);
        break;
      case 'status':
        st.setStatus(msg.kind, msg.active ? msg.s : null);
        break;
      case 'download':
        download(msg.name, base64ToBytes(msg.data));
        break;
    }
  }

  private collectStrings(p: { k: string; d?: string; shown?: string; buttons?: string[] }, d: Record<string, string>, s: Record<string, string>): void {
    if (p.d !== undefined) d[p.k] = p.d;
    if (p.shown !== undefined) s[p.k] = p.shown;
    if (p.buttons) p.buttons.slice(0, SELECTOR_CHOICES.length).forEach((b, i) => (d[`${p.k}#${i}`] = b));
  }

  // UiActions ----------------------------------------------------------------------------------------------------

  setParam(key: string, value: number): void {
    this.send({ t: 'set', k: key, v: value });
  }

  setParamText(key: string, text: string): void {
    this.send({ t: 'text', k: key, s: text });
  }

  beginGesture(key: string): void {
    this.send({ t: 'gesture', k: key, on: true });
  }

  endGesture(key: string): void {
    this.send({ t: 'gesture', k: key, on: false });
  }

  prevSlot(): void {
    this.send({ t: 'prev' });
  }

  nextSlot(): void {
    this.send({ t: 'next' });
  }

  selectSlot(slot: number): void {
    this.send({ t: 'select', slot });
  }

  store(): void {
    this.send({ t: 'store' });
  }

  storeTo(slot: number): void {
    this.send({ t: 'store_here', slot });
  }

  rename(slot: number, text: string): void {
    this.send({ t: 'rename', slot, s: text });
  }

  copySlot(from: number, to: number): void {
    if (from !== to) this.send({ t: 'copy', from, to });
  }

  loadFile(): void {
    if (this.platform === 'desktop') {
      this.send({ t: 'open_file' }); // the native side shows the OS open dialog
      return;
    }
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.vcx3,.vcx3bank';
    input.addEventListener('change', () => {
      const file = input.files?.[0];
      if (file) this.dropFile(file);
    });
    input.click(); // Cancel fires no change: nothing happens (§5.4)
  }

  dropFile(file: File): void {
    const name = file.name;
    file
      .slice(0, MAX_FILE_BYTES + 1)
      .arrayBuffer()
      .then(
        (buf) => this.send({ t: 'import', name, data: bytesToBase64(new Uint8Array(buf)) }),
        () => this.send({ t: 'read_error', name }),
      );
  }

  exportBank(): void {
    this.send({ t: 'export_bank' });
  }

  exportRegistration(): void {
    this.send({ t: 'export_registration' });
  }

  resetTrim(key: string): void {
    this.send({ t: 'reset_trim', k: key });
  }

  resetAllTrims(): void {
    this.send({ t: 'reset_all_trims' });
  }

  openDeviceSelector(): void {
    this.send({ t: 'devices' });
  }

  setMidiInput(id: string, enabled: boolean): void {
    this.web?.setMidiInput(id, enabled);
  }

  noteOn(note: number): void {
    this.send({ t: 'note', note, on: true });
  }

  noteOff(note: number): void {
    this.send({ t: 'note', note, on: false });
  }

  footswitch(): void {
    this.send({ t: 'footswitch' });
  }

  start(): void {
    this.st.setStarted();
    this.web?.start();
  }
}

/** Web export: the file is offered as a download (§5.4). */
function download(name: string, bytes: Uint8Array): void {
  const url = URL.createObjectURL(new Blob([bytes as BlobPart], { type: 'application/octet-stream' }));
  const a = document.createElement('a');
  a.href = url;
  a.download = name;
  a.rel = 'noopener';
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 0);
}
