// Test-only fake of the core behind the bridge: it answers the UI's protocol messages the way the core does, from
// a small in-memory model. Used by Vitest and by the screenshot harness; never part of ui/dist.

import type { Transport } from '../../src/bridge';
import type { Build } from '../../src/model';
import { KEY, PARAMS, SLOT_COUNT, TRIMS, paramInfo } from '../../src/model';
import type { HostMessage, ParamState, UiMessage } from '../../src/protocol';
import { base64ToBytes } from '../../src/protocol';
import type { MidiInput } from '../../src/store.svelte';
import {
  normaliseName,
  parseTyped,
  selectorButtons,
  settingDisplay,
  shortenFileName,
  shownValue,
  tooltip,
  trimDisplay,
} from './strings';

const REG_KEYS = PARAMS.slice(0, 30).map((p) => p.id);
const INIT: Record<string, number> = Object.fromEntries(REG_KEYS.map((k) => [k, 0]));
Object.assign(INIT, { u_16: 8, u_513: 8, u_8: 8, l_8: 8, l_4: 8, perc_vol: 100, perc_decay: 40, click: 40, bass: 64, treble: 64 });

const GLOBAL_DEFAULTS: Record<string, number> = {
  g_volume: 100,
  g_tune: 64,
  expression: 127,
  ch_upper: 0,
  ch_lower: 2,
  mode: 0,
  rot_stereo: 0,
  top_filters: 0,
  kbd_play: 1,
  zoom: 0,
  window_scale: 0,
  ...Object.fromEntries(TRIMS.map((t) => [t.id, t.def])),
};

const RANGES: Record<string, [number, number]> = {
  expression: [0, 127],
  ch_upper: [0, 16],
  ch_lower: [1, 16],
  mode: [0, 1],
  rot_stereo: [0, 1],
  top_filters: [0, 1],
  kbd_play: [0, 1],
  zoom: [0, 200],
  window_scale: [0, 2000],
  ...Object.fromEntries(TRIMS.map((t) => [t.id, [t.min, t.max] as [number, number]])),
};

function range(key: string): [number, number] {
  if (key in RANGES) return RANGES[key];
  const p = paramInfo(key);
  return [p.min, p.max];
}

function validValue(key: string, v: number): boolean {
  const [lo, hi] = range(key);
  if (key === KEY.zoom) return v === 0 || (v >= 50 && v <= 200 && v % 10 === 0);
  return Number.isInteger(v) && v >= lo && v <= hi;
}

interface Slot {
  reg: Record<string, number>;
  name: string;
}

export interface FakeCoreOptions {
  platform?: Build;
  /** Deliver replies synchronously (tests) or on a microtask (harness). */
  sync?: boolean;
}

export class FakeCore {
  readonly platform: Build;
  values: Record<string, number>;
  bank: Slot[];
  slot = 1;
  name = 'INIT';
  edited = false;
  pendingNotice: string | null = null;
  status: { kind: 'not_saved' | 'no_audio' | 'save_failed'; text: string }[] = [];
  /** Web page side (test stand-in): Web MIDI availability and inputs; null = not reported. */
  midi: { available: boolean; inputs: MidiInput[] } | null = null;
  /** Every message received, for assertions. */
  readonly received: UiMessage[] = [];
  readonly gestures: string[] = [];
  readonly notes: string[] = [];
  private handler: ((msg: unknown) => void) | null = null;
  private readonly sync: boolean;

  constructor(o: FakeCoreOptions = {}) {
    this.platform = o.platform ?? 'standalone';
    this.sync = o.sync ?? true;
    this.values = { ...INIT, ...GLOBAL_DEFAULTS, kbd_play: this.platform === 'plugin' ? 0 : 1 };
    this.bank = Array.from({ length: SLOT_COUNT }, () => ({ reg: { ...INIT }, name: 'INIT' }));
  }

  /** The transport the UI's bridge uses: JSON strings in both directions, like the real ones. */
  transport(): Transport {
    return {
      send: (json) => this.receive(JSON.parse(json) as UiMessage),
      listen: (h) => {
        this.handler = h;
        return () => {
          if (this.handler === h) this.handler = null;
        };
      },
    };
  }

  emit(msg: HostMessage): void {
    const h = this.handler;
    if (!h) return;
    const json = JSON.stringify(msg);
    if (this.sync) h(json);
    else queueMicrotask(() => h(json));
  }

  private law(): number {
    return this.values.trim_law;
  }

  paramState(k: string): ParamState {
    const v = this.values[k];
    const p: ParamState = { value: v, display: '', typed: '' };
    const isHost = PARAMS.some((x) => x.id === k);
    if (isHost) {
      p.display = tooltip(k, v, this.law());
      if (paramInfo(k).kind === 'knob' || paramInfo(k).kind === 'drawbar') p.typed = shownValue(k, v);
      if (k === 'u_sel' || k === 'l_sel') p.buttons = selectorButtons(v);
    } else if (TRIMS.some((t) => t.id === k)) {
      p.display = trimDisplay(k, v);
      p.typed = p.display.split(' ')[0];
    } else if (k !== 'expression' && k !== 'window_scale') {
      p.display = settingDisplay(k, v);
    }
    return p;
  }

  private paramMsg(k: string): HostMessage {
    return { t: 'param', field: k, ...this.paramState(k) };
  }

  snapshot(): HostMessage {
    return {
      t: 'snapshot',
      platform: this.platform,
      params: Object.fromEntries(Object.keys(this.values).map((k) => [k, this.paramState(k)])),
      edited: this.edited,
      slot: this.slot,
      panel_name: this.name,
      slots: this.bank.map((s) => s.name),
      status: this.status,
      notice: this.pendingNotice ?? undefined,
    };
  }

  private setValue(k: string, v: number, markEdited = true): void {
    if (!(k in this.values) || !validValue(k, v) || this.values[k] === v) return;
    this.values[k] = v;
    this.emit(this.paramMsg(k));
    if (k === 'trim_law') for (const d of REG_KEYS.filter((x) => /^[ul]_\d+$/.test(x))) this.emit(this.paramMsg(d));
    if (markEdited && REG_KEYS.includes(k)) this.setEdited(true);
  }

  private setEdited(e: boolean): void {
    if (this.edited === e) return;
    this.edited = e;
    this.emit({ t: 'edited', value: e });
  }

  notice(text: string): void {
    this.emit({ t: 'notice', text });
  }

  selectSlot(n: number): void {
    const s = this.bank[n - 1];
    for (const k of REG_KEYS) this.setValue(k, s.reg[k], false);
    this.name = s.name;
    this.slot = n;
    this.emit({ t: 'panel_name', name: this.name });
    this.emit({ t: 'slot', slot: n });
    this.setEdited(false);
  }

  /** Writes a slot; like the core, `slot_name` goes out only when the name changes. */
  private writeSlot(n: number, s: Slot): void {
    const changed = this.bank[n - 1].name !== s.name;
    this.bank[n - 1] = { reg: { ...s.reg }, name: s.name };
    if (changed) this.emit({ t: 'slot_name', slot: n, name: s.name });
  }

  private storeTo(n: number): void {
    this.writeSlot(n, { reg: Object.fromEntries(REG_KEYS.map((k) => [k, this.values[k]])), name: this.name });
    if (this.slot !== n) {
      this.slot = n;
      this.emit({ t: 'slot', slot: n });
    }
    this.setEdited(false);
    this.notice(`Stored to ${n}`);
  }

  private importFile(name: string, bytes: Uint8Array): void {
    const short = shortenFileName(name);
    const lower = name.toLowerCase();
    let doc: unknown = null;
    try {
      if (bytes.length > 1024 * 1024) throw new Error('too large');
      doc = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes));
    } catch {
      doc = null;
    }
    const regOf = (o: Record<string, unknown>): Slot | null => {
      if (typeof o.name !== 'string' || !Array.isArray(o.upper) || !Array.isArray(o.lower)) return null;
      if (o.upper.length !== 9 || o.lower.length !== 9) return null;
      const vals = [...o.upper, o.upper_sel, ...o.lower, o.lower_sel, o.perc_4, o.perc_223, o.perc_vol, o.perc_decay, o.click, o.overdrive, o.bass, o.treble, o.rotary_on, o.rotary_fast];
      const reg: Record<string, number> = {};
      for (let i = 0; i < REG_KEYS.length; i++) {
        const v = vals[i];
        if (typeof v !== 'number' || !validValue(REG_KEYS[i], v)) return null;
        reg[REG_KEYS[i]] = v;
      }
      return { reg, name: normaliseName(o.name) };
    };
    const obj = doc !== null && typeof doc === 'object' && !Array.isArray(doc) ? (doc as Record<string, unknown>) : null;
    if (obj && obj.vtx3 === 1 && lower.endsWith('.vtx3')) {
      const r = regOf(obj);
      if (r) {
        for (const k of REG_KEYS) this.setValue(k, r.reg[k], false);
        this.name = r.name;
        this.emit({ t: 'panel_name', name: r.name });
        this.setEdited(true);
        this.notice(`Loaded ${short}`);
        return;
      }
    }
    if (obj && obj.vtx3 === 1 && lower.endsWith('.vtx3bank') && Array.isArray(obj.registrations) && obj.registrations.length === 64) {
      const regs = obj.registrations.map((x) => (x && typeof x === 'object' ? regOf(x as Record<string, unknown>) : null));
      if (regs.every((r) => r !== null)) {
        (regs as Slot[]).forEach((s, i) => this.writeSlot(i + 1, s));
        this.notice(`Bank loaded from ${short}`);
        return;
      }
    }
    this.notice(`Not a VTX-3 file: ${short}`);
  }

  private registrationJson(s: Slot): Record<string, unknown> {
    const r = s.reg;
    const fs = ['16', '513', '8', '4', '223', '2', '135', '113', '1'];
    return {
      name: s.name,
      upper: fs.map((f) => r[`u_${f}`]),
      upper_sel: r.u_sel,
      lower: fs.map((f) => r[`l_${f}`]),
      lower_sel: r.l_sel,
      perc_4: r.perc_4,
      perc_223: r.perc_223,
      perc_vol: r.perc_vol,
      perc_decay: r.perc_decay,
      click: r.click,
      overdrive: r.overdrive,
      bass: r.bass,
      treble: r.treble,
      rotary_on: r.rot_on,
      rotary_fast: r.rot_fast,
    };
  }

  private exportFile(name: string, json: unknown): void {
    if (this.platform !== 'web') return; // desktop: the native save dialog
    this.emit({ t: 'download', name, text: JSON.stringify(json, null, 2) + '\n' });
  }

  receive(msg: UiMessage): void {
    this.received.push(msg);
    switch (msg.t) {
      case 'hello':
        this.emit(this.snapshot());
        this.pendingNotice = null;
        if (this.midi) this.emit({ t: 'midi_inputs', ...this.midi });
        break;
      case 'set':
        this.setValue(msg.field, msg.value);
        break;
      case 'type': {
        const v = parseTyped(msg.field, msg.text);
        if (v !== null) this.setValue(msg.field, v);
        break;
      }
      case 'gesture':
        this.gestures.push(`${msg.phase} ${msg.field}`);
        break;
      case 'prev_slot':
        this.selectSlot(this.slot === 1 ? SLOT_COUNT : this.slot - 1);
        break;
      case 'next_slot':
        this.selectSlot(this.slot === SLOT_COUNT ? 1 : this.slot + 1);
        break;
      case 'select_slot':
        if (msg.slot >= 1 && msg.slot <= SLOT_COUNT) this.selectSlot(msg.slot);
        break;
      case 'store':
        this.storeTo(this.slot);
        break;
      case 'store_here':
        this.storeTo(msg.slot);
        break;
      case 'rename': {
        const n = normaliseName(msg.text);
        this.writeSlot(msg.slot, { ...this.bank[msg.slot - 1], name: n });
        if (msg.slot === this.slot && this.name !== n) {
          this.name = n;
          this.emit({ t: 'panel_name', name: n });
        }
        break;
      }
      case 'copy_slot':
        if (msg.from !== msg.to) this.writeSlot(msg.to, this.bank[msg.from - 1]);
        break;
      case 'import':
        this.importFile(msg.name, base64ToBytes(msg.data));
        break;
      case 'file_read_error':
        this.notice(`Could not read ${shortenFileName(msg.name)}`);
        break;
      case 'export':
        if (msg.what === 'bank') {
          this.exportFile('VTX-3 bank.vtx3bank', { vtx3: 1, registrations: this.bank.map((s) => this.registrationJson(s)) });
        } else {
          this.exportFile(`${this.name.replace(/[^A-Za-z0-9 _-]/g, '_') || 'registration'}.vtx3`, {
            vtx3: 1,
            ...this.registrationJson({ reg: Object.fromEntries(REG_KEYS.map((k) => [k, this.values[k]])), name: this.name }),
          });
        }
        break;
      case 'reset_trim': {
        const t = TRIMS.find((x) => x.id === msg.field);
        if (t) this.setValue(t.id, t.def);
        break;
      }
      case 'reset_all_trims':
        for (const t of TRIMS) this.setValue(t.id, t.def);
        break;
      case 'key':
        this.notes.push(`${msg.on ? 'on' : 'off'} ${msg.note}`);
        break;
      case 'release_keys':
        this.notes.push('release');
        break;
      case 'footswitch':
        this.setValue('rot_fast', this.values.rot_fast ? 0 : 1);
        break;
      case 'midi_enable':
        if (this.midi) {
          this.midi = { ...this.midi, inputs: this.midi.inputs.map((i) => (i.id === msg.id ? { ...i, enabled: msg.enabled } : i)) };
          this.emit({ t: 'midi_inputs', ...this.midi });
        }
        break;
      case 'open_file':
      case 'devices':
        break;
    }
  }
}
