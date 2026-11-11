// Test-only fake of the core behind the bridge: it answers the UI's protocol messages the way the core does, from
// a small in-memory model. Used by Vitest and by the screenshot harness; never part of ui/dist.

import type { Transport } from '../../src/bridge';
import type { Build } from '../../src/model';
import { KEY, PARAMS, SLOT_COUNT, TRIMS, paramInfo } from '../../src/model';
import type { HostMessage, ParamMsg, UiMessage } from '../../src/protocol';
import { base64ToBytes, bytesToBase64 } from '../../src/protocol';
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
  status: { kind: 'not_saved_in_browser' | 'no_audio_output' | 'could_not_save_state'; s: string }[] = [];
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

  /** The transport the UI's bridge uses. */
  transport(): Transport {
    return {
      send: (msg) => this.receive(msg as UiMessage),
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
    const copy = JSON.parse(JSON.stringify(msg)) as unknown;
    if (this.sync) h(copy);
    else queueMicrotask(() => h(copy));
  }

  private law(): number {
    return this.values.trim_law;
  }

  paramMsg(k: string): ParamMsg {
    const v = this.values[k];
    const p: ParamMsg = { k, v };
    const isHost = PARAMS.some((x) => x.id === k);
    if (isHost) {
      p.d = tooltip(k, v, this.law());
      if (paramInfo(k).kind === 'knob' || paramInfo(k).kind === 'drawbar') p.shown = shownValue(k, v);
      if (k === 'u_sel' || k === 'l_sel') p.buttons = selectorButtons(v);
    } else if (TRIMS.some((t) => t.id === k)) {
      p.d = trimDisplay(k, v);
    } else {
      p.d = settingDisplay(k, v);
    }
    return p;
  }

  snapshot(): HostMessage {
    return {
      t: 'snapshot',
      platform: this.platform,
      params: Object.keys(this.values).map((k) => this.paramMsg(k)),
      slot: this.slot,
      name: this.name,
      edited: this.edited,
      names: this.bank.map((s) => s.name),
      notice: this.pendingNotice ?? undefined,
      status: this.status,
    };
  }

  private setValue(k: string, v: number, markEdited = true): void {
    if (!(k in this.values) || !validValue(k, v) || this.values[k] === v) return;
    this.values[k] = v;
    this.emit({ t: 'param', ...this.paramMsg(k) });
    if (k === 'trim_law') for (const d of REG_KEYS.filter((x) => /^[ul]_\d+$/.test(x))) this.emit({ t: 'param', ...this.paramMsg(d) });
    if (markEdited && REG_KEYS.includes(k)) this.setEdited(true);
  }

  private setEdited(e: boolean): void {
    if (this.edited === e) return;
    this.edited = e;
    this.emit({ t: 'edited', v: e });
  }

  notice(s: string): void {
    this.emit({ t: 'notice', s });
  }

  selectSlot(n: number): void {
    const s = this.bank[n - 1];
    for (const k of REG_KEYS) this.setValue(k, s.reg[k], false);
    this.name = s.name;
    this.slot = n;
    this.emit({ t: 'name', s: this.name });
    this.emit({ t: 'slot', v: n });
    this.setEdited(false);
  }

  private storeTo(n: number): void {
    this.bank[n - 1] = { reg: Object.fromEntries(REG_KEYS.map((k) => [k, this.values[k]])), name: this.name };
    this.emit({ t: 'slot_name', slot: n, s: this.name });
    if (this.slot !== n) {
      this.slot = n;
      this.emit({ t: 'slot', v: n });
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
    if (obj && obj.vcx3 === 1 && lower.endsWith('.vcx3')) {
      const r = regOf(obj);
      if (r) {
        for (const k of REG_KEYS) this.setValue(k, r.reg[k], false);
        this.name = r.name;
        this.emit({ t: 'name', s: r.name });
        this.setEdited(true);
        this.notice(`Loaded ${short}`);
        return;
      }
    }
    if (obj && obj.vcx3 === 1 && lower.endsWith('.vcx3bank') && Array.isArray(obj.registrations) && obj.registrations.length === 64) {
      const regs = obj.registrations.map((x) => (x && typeof x === 'object' ? regOf(x as Record<string, unknown>) : null));
      if (regs.every((r) => r !== null)) {
        this.bank = regs as Slot[];
        this.bank.forEach((s, i) => this.emit({ t: 'slot_name', slot: i + 1, s: s.name }));
        this.notice(`Bank loaded from ${short}`);
        return;
      }
    }
    this.notice(`Not a VCX3 file: ${short}`);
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
    const data = bytesToBase64(new TextEncoder().encode(JSON.stringify(json, null, 2) + '\n'));
    this.emit({ t: 'download', name, data });
  }

  receive(msg: UiMessage): void {
    this.received.push(msg);
    switch (msg.t) {
      case 'hello':
        this.emit(this.snapshot());
        this.pendingNotice = null;
        break;
      case 'set':
        this.setValue(msg.k, msg.v);
        break;
      case 'text': {
        const v = parseTyped(msg.k, msg.s);
        if (v !== null) this.setValue(msg.k, v);
        break;
      }
      case 'gesture':
        this.gestures.push(`${msg.on ? 'begin' : 'end'} ${msg.k}`);
        break;
      case 'prev':
        this.selectSlot(this.slot === 1 ? SLOT_COUNT : this.slot - 1);
        break;
      case 'next':
        this.selectSlot(this.slot === SLOT_COUNT ? 1 : this.slot + 1);
        break;
      case 'select':
        if (msg.slot >= 1 && msg.slot <= SLOT_COUNT) this.selectSlot(msg.slot);
        break;
      case 'store':
        this.storeTo(this.slot);
        break;
      case 'store_here':
        this.storeTo(msg.slot);
        break;
      case 'rename': {
        const n = normaliseName(msg.s);
        this.bank[msg.slot - 1].name = n;
        this.emit({ t: 'slot_name', slot: msg.slot, s: n });
        if (msg.slot === this.slot) {
          this.name = n;
          this.emit({ t: 'name', s: n });
        }
        break;
      }
      case 'copy':
        if (msg.from !== msg.to) {
          const s = this.bank[msg.from - 1];
          this.bank[msg.to - 1] = { reg: { ...s.reg }, name: s.name };
          this.emit({ t: 'slot_name', slot: msg.to, s: s.name });
        }
        break;
      case 'import':
        this.importFile(msg.name, base64ToBytes(msg.data));
        break;
      case 'read_error':
        this.notice(`Could not read ${shortenFileName(msg.name)}`);
        break;
      case 'export_bank':
        this.exportFile('VCX3 bank.vcx3bank', { vcx3: 1, registrations: this.bank.map((s) => this.registrationJson(s)) });
        break;
      case 'export_registration':
        this.exportFile(`${this.name.replace(/[^A-Za-z0-9 _-]/g, '_') || 'registration'}.vcx3`, {
          vcx3: 1,
          ...this.registrationJson({ reg: Object.fromEntries(REG_KEYS.map((k) => [k, this.values[k]])), name: this.name }),
        });
        break;
      case 'reset_trim': {
        const t = TRIMS.find((x) => x.id === msg.k);
        if (t) this.setValue(t.id, t.def);
        break;
      }
      case 'reset_all_trims':
        for (const t of TRIMS) this.setValue(t.id, t.def);
        break;
      case 'note':
        this.notes.push(`${msg.on ? 'on' : 'off'} ${msg.note}`);
        break;
      case 'footswitch':
        this.setValue('rot_fast', this.values.rot_fast ? 0 : 1);
        break;
      case 'release_keys':
      case 'open_file':
      case 'devices':
        break;
    }
  }
}
