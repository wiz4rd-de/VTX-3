// All host communication of the UI (docs/ARCHITECTURE.md §12). A Transport carries protocol messages — one JSON
// string each — between the UI and its host: JUCE's native integration on desktop, a MessagePort supplied by the
// web page (the AudioWorkletNode's port, or the page's own channel in front of it) on the web. The Bridge
// implements UiActions by sending messages and writes the Store only from messages it receives (R-S3).

import type { UiActions } from './actions';
import type { Store } from './store.svelte';
import type { HostMessage, UiMessage } from './protocol';
import { JUCE_EVENT, bytesToBase64, decode, encode } from './protocol';
import { SELECTOR_CHOICES } from './model';

/** A bidirectional channel of JSON strings. */
export interface Transport {
  send(json: string): void;
  /** Registers the handler for incoming payloads; returns a function that removes it. */
  listen(handler: (payload: unknown) => void): () => void;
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
 * Desktop transport (standalone and plugin editor): UI → native `emitEvent("vtx3", json)`; native → UI
 * `emitEventIfBrowserIsVisible("vtx3", json)` (§12 "Transport").
 */
export class JuceTransport implements Transport {
  constructor(
    private readonly backend: JuceBackend,
    private readonly eventId: string = JUCE_EVENT,
  ) {}

  send(json: string): void {
    this.backend.emitEvent(this.eventId, json);
  }

  listen(handler: (payload: unknown) => void): () => void {
    const token = this.backend.addEventListener(this.eventId, (payload) => handler(payload));
    return () => this.backend.removeEventListener(token);
  }
}

/** The MessagePort surface used. */
export interface PortLike {
  postMessage(msg: unknown): void;
  addEventListener(type: 'message', fn: (e: MessageEvent) => void): void;
  removeEventListener(type: 'message', fn: (e: MessageEvent) => void): void;
  start?(): void;
}

/** Web transport: `port.postMessage(json)` in both directions (§12 "Transport"). */
export class PortTransport implements Transport {
  constructor(private readonly port: PortLike) {}

  send(json: string): void {
    this.port.postMessage(json);
  }

  listen(handler: (payload: unknown) => void): () => void {
    const fn = (e: MessageEvent) => handler(e.data);
    this.port.addEventListener('message', fn);
    this.port.start?.();
    return () => this.port.removeEventListener('message', fn);
  }
}

// ---------------------------------------------------------------------------------------------------------------

/** Web-only page service outside the protocol (§5.6). */
export interface WebServices {
  /** The first user gesture: start audio and request Web MIDI. */
  start(): void;
}

export type Platform = 'desktop' | 'web';

/** Largest file the core accepts (§4.5); one byte more is enough for it to reject a larger file. */
const MAX_FILE_BYTES = 1024 * 1024;

export class Bridge implements UiActions {
  private unlisten: (() => void) | null = null;

  constructor(
    private readonly st: Store,
    private readonly transport: Transport,
    private readonly platform: Platform,
    private readonly web?: WebServices,
  ) {}

  /** Starts listening and says hello; the core answers with the snapshot, before which nothing shows (R-S3). */
  connect(): void {
    this.unlisten = this.transport.listen((payload) => {
      for (const msg of decode(payload)) this.apply(msg);
    });
    this.send({ t: 'hello', v: 1 });
  }

  disconnect(): void {
    this.unlisten?.();
    this.unlisten = null;
  }

  private send(msg: UiMessage): void {
    this.transport.send(encode(msg));
  }

  private applyParam(field: string, p: { value: number; display: string; typed: string; buttons?: string[] }): void {
    const st = this.st;
    st.setDisplay(field, p.display);
    st.setShown(field, p.typed);
    if (p.buttons) p.buttons.slice(0, SELECTOR_CHOICES.length).forEach((b, i) => st.setDisplay(`${field}#${i}`, b));
    st.setValue(field, p.value);
  }

  /** Applies one message. Changes that arrive before the first snapshot are dropped (it supersedes them). */
  apply(msg: HostMessage): void {
    const st = this.st;
    if (msg.t === 'snapshot') {
      const values: Record<string, number> = {};
      const displays: Record<string, string> = {};
      const shown: Record<string, string> = {};
      for (const [field, p] of Object.entries(msg.params)) {
        values[field] = p.value;
        displays[field] = p.display;
        shown[field] = p.typed;
        p.buttons?.slice(0, SELECTOR_CHOICES.length).forEach((b, i) => (displays[`${field}#${i}`] = b));
      }
      st.applySnapshot({
        build: msg.platform,
        values,
        displays,
        shown,
        slot: msg.slot,
        name: msg.panel_name,
        edited: msg.edited,
        names: msg.slots,
        notice: msg.notice ?? null,
        status: msg.status,
      });
      return;
    }
    if (msg.t === 'midi_inputs') {
      st.setMidi(msg.available, msg.inputs); // from the web page, independent of the core's snapshot
      return;
    }
    if (!st.connected) return;
    switch (msg.t) {
      case 'param':
        this.applyParam(msg.field, msg);
        break;
      case 'edited':
        st.setPanel({ edited: msg.value });
        break;
      case 'slot':
        st.setPanel({ slot: msg.slot });
        break;
      case 'panel_name':
        st.setPanel({ name: msg.name });
        break;
      case 'slot_name':
        st.setSlotName(msg.slot, msg.name);
        break;
      case 'notice':
        st.showNotice(msg.text);
        break;
      case 'status':
        st.setStatusList(msg.items);
        break;
      case 'download':
        download(msg.name, msg.text);
        break;
    }
  }

  // UiActions ----------------------------------------------------------------------------------------------------

  setParam(key: string, value: number): void {
    if (!Number.isFinite(value)) return;
    this.send({ t: 'set', field: key, value: Math.round(value) }); // a JSON integer, never a fraction (§12)
  }

  setParamText(key: string, text: string): void {
    this.send({ t: 'type', field: key, text });
  }

  beginGesture(key: string): void {
    this.send({ t: 'gesture', field: key, phase: 'begin' });
  }

  endGesture(key: string): void {
    this.send({ t: 'gesture', field: key, phase: 'end' });
  }

  prevSlot(): void {
    this.send({ t: 'prev_slot' });
  }

  nextSlot(): void {
    this.send({ t: 'next_slot' });
  }

  selectSlot(slot: number): void {
    this.send({ t: 'select_slot', slot });
  }

  store(): void {
    this.send({ t: 'store' });
  }

  storeTo(slot: number): void {
    this.send({ t: 'store_here', slot });
  }

  rename(slot: number, text: string): void {
    this.send({ t: 'rename', slot, text });
  }

  copySlot(from: number, to: number): void {
    if (from !== to) this.send({ t: 'copy_slot', from, to }); // dropping a row onto itself does nothing
  }

  loadFile(): void {
    if (this.platform === 'desktop') {
      this.send({ t: 'open_file' }); // the native side shows the OS open dialog
      return;
    }
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.vtx3,.vtx3bank';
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
        // The bytes never reach the core; it raises "Could not read ‹file name›" (§5.4).
        () => this.send({ t: 'file_read_error', name }),
      );
  }

  exportBank(): void {
    this.send({ t: 'export', what: 'bank' });
  }

  exportRegistration(): void {
    this.send({ t: 'export', what: 'registration' });
  }

  resetTrim(key: string): void {
    this.send({ t: 'reset_trim', field: key });
  }

  resetAllTrims(): void {
    this.send({ t: 'reset_all_trims' });
  }

  openDeviceSelector(): void {
    this.send({ t: 'devices' });
  }

  setMidiInput(id: string, enabled: boolean): void {
    this.send({ t: 'midi_enable', id, enabled });
  }

  noteOn(note: number): void {
    this.send({ t: 'key', note, on: true });
  }

  noteOff(note: number): void {
    this.send({ t: 'key', note, on: false });
  }

  releaseKeys(): void {
    this.send({ t: 'release_keys' });
  }

  footswitch(): void {
    this.send({ t: 'footswitch' });
  }

  start(): void {
    this.st.setStarted();
    this.web?.start();
  }
}

/** Web export: the core's file text is offered as a download (§5.4). */
function download(name: string, text: string): void {
  const url = URL.createObjectURL(new Blob([text], { type: 'application/octet-stream' }));
  const a = document.createElement('a');
  a.href = url;
  a.download = name;
  a.rel = 'noopener';
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 0);
}
