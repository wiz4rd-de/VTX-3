// The UI state store. It is written only by the bridge, from messages of the core and the host (R-S3): first a full
// snapshot, then incremental changes. Nothing here is set optimistically by a control; UI-only state (open overlay,
// selected manager row, hover) lives in ui.svelte.ts.

import type { Build, Mode } from './model';
import { KEY, PARAM_IDS, SLOT_COUNT } from './model';

export const NOTICE_MS = 4000;

export interface MidiInput {
  id: string;
  name: string;
  enabled: boolean;
}

/** Status conditions of §5.3, in priority order. */
export type StatusKind = 'not_saved_in_browser' | 'no_audio_output' | 'could_not_save_state';
export const STATUS_ORDER: readonly StatusKind[] = ['not_saved_in_browser', 'no_audio_output', 'could_not_save_state'];

/** Everything the core sends in its snapshot (R-S3). */
export interface Snapshot {
  build: Build;
  /** Every param value by bridge key (registration fields, performance settings, settings, trims). */
  values: Record<string, number>;
  /** Display strings by key: tooltips (R-P3), `<selector>#<button>` tooltips, setting and trim displays. */
  displays: Record<string, string>;
  /** Typed-entry initial text by key (R-P3 "v shown and typed"). */
  shown: Record<string, string>;
  slot: number;
  name: string;
  edited: boolean;
  names: string[];
  /** A notice raised while no UI was connected (§5.3), shown on connect. */
  notice?: string | null;
  status?: Partial<Record<StatusKind, string | null>>;
}

export class Store {
  /** True once the first snapshot has been applied. Nothing value-bearing renders before that. */
  connected = $state(false);
  build = $state<Build>('web');
  values = $state<Record<string, number>>(Object.fromEntries(PARAM_IDS.map((id) => [id, 0])));
  displays = $state<Record<string, string>>({});
  shown = $state<Record<string, string>>({});
  slot = $state(1);
  name = $state('');
  edited = $state(false);
  names = $state<string[]>(Array.from({ length: SLOT_COUNT }, () => ''));

  /** Current notice text, shown for 4 s; a new notice replaces it (§5.3). */
  notice = $state<string | null>(null);
  /** Active status conditions with their text (§5.3); absent = inactive. */
  status = $state<Partial<Record<StatusKind, string>>>({});

  /** Web MIDI (§5.5): null until the web layer reports; false shows the fallback text. */
  midiAvailable = $state<boolean | null>(null);
  midiInputs = $state<MidiInput[]>([]);

  /** Web: false until the first user gesture (§5.6); LEDs are dark while false. */
  started = $state(false);

  private noticeTimer: ReturnType<typeof setTimeout> | null = null;
  private listeners = new Map<string, Set<(v: number) => void>>();

  get mode(): Mode {
    return this.values[KEY.mode] === 1 ? 'dual' : 'single';
  }

  get keyboardPlay(): boolean {
    return this.values[KEY.keyboardPlay] === 1;
  }

  get zoom(): number {
    return this.values[KEY.zoom];
  }

  /** LEDs are lit except on the web before the first gesture (§5.6). */
  get lit(): boolean {
    return this.build !== 'web' || this.started;
  }

  /** The status message to show when no notice is showing: the first active one in §5.3 order, or null. */
  get statusMessage(): string | null {
    for (const k of STATUS_ORDER) {
      const text = this.status[k];
      if (text !== undefined) return text;
    }
    return null;
  }

  /** "Could not save state: ‹reason›" while saving fails (Settings status line, F-7), or null. */
  get saveError(): string | null {
    return this.status.could_not_save_state ?? null;
  }

  /** `12 GOSPEL`, or `12` for an empty name (§5.2). */
  get slotLabel(): string {
    return this.name === '' ? String(this.slot) : `${this.slot} ${this.name}`;
  }

  applySnapshot(s: Snapshot): void {
    this.build = s.build;
    this.values = { ...Object.fromEntries(PARAM_IDS.map((id) => [id, 0])), ...s.values };
    this.displays = { ...s.displays };
    this.shown = { ...s.shown };
    this.slot = s.slot;
    this.name = s.name;
    this.edited = s.edited;
    this.names = Array.from({ length: SLOT_COUNT }, (_, i) => s.names[i] ?? '');
    this.status = {};
    for (const [k, v] of Object.entries(s.status ?? {})) this.setStatus(k as StatusKind, v ?? null);
    this.connected = true;
    for (const id of Object.keys(this.values)) this.emit(id, this.values[id]);
    if (s.notice) this.showNotice(s.notice);
  }

  setValue(id: string, value: number): void {
    this.values[id] = value;
    this.emit(id, value);
  }

  setDisplay(id: string, display: string): void {
    this.displays[id] = display;
  }

  setShown(id: string, shown: string): void {
    this.shown[id] = shown;
  }

  setPanel(p: { slot?: number; name?: string; edited?: boolean }): void {
    if (p.slot !== undefined) this.slot = p.slot;
    if (p.name !== undefined) this.name = p.name;
    if (p.edited !== undefined) this.edited = p.edited;
  }

  setSlotName(slot: number, name: string): void {
    if (slot >= 1 && slot <= SLOT_COUNT) this.names[slot - 1] = name;
  }

  /** `text` null clears the condition. */
  setStatus(kind: StatusKind, text: string | null): void {
    if (!STATUS_ORDER.includes(kind)) return;
    const next = { ...this.status };
    if (text === null) delete next[kind];
    else next[kind] = text;
    this.status = next;
  }

  setMidi(available: boolean, inputs: MidiInput[]): void {
    this.midiAvailable = available;
    this.midiInputs = inputs;
  }

  setStarted(): void {
    this.started = true;
  }

  /** Shows a notice for 4 s, replacing the current one (§5.3). */
  showNotice(text: string): void {
    this.notice = text;
    if (this.noticeTimer !== null) clearTimeout(this.noticeTimer);
    this.noticeTimer = setTimeout(() => {
      this.notice = null;
      this.noticeTimer = null;
    }, NOTICE_MS);
  }

  /** Subscribes to every value written for a key (used to retire in-flight targets, inflight.ts). */
  onValue(id: string, fn: (v: number) => void): () => void {
    let set = this.listeners.get(id);
    if (!set) {
      set = new Set();
      this.listeners.set(id, set);
    }
    set.add(fn);
    return () => set.delete(fn);
  }

  private emit(id: string, v: number): void {
    const set = this.listeners.get(id);
    if (set) for (const fn of set) fn(v);
  }
}
