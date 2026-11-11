// The UI bridge protocol (docs/ARCHITECTURE.md §12): JSON objects tagged by "t", each serialised as one UTF-8
// string. This module is the only place that knows message shapes; bridge.ts sends and applies them.

import type { Build } from './model';
import type { MidiInput, StatusKind } from './store.svelte';

/** JUCE native-integration event ID, the same in both directions (payload: the JSON string). */
export const JUCE_EVENT = 'vcx3';

// ---------------------------------------------------------------------------------------------------------------
// UI → core (and, for midi_enable, the web page)

export type UiMessage =
  | { t: 'hello'; v: 1 }
  /** `value` is always a JSON integer (the core ignores a fraction or a string). */
  | { t: 'set'; field: string; value: number }
  | { t: 'gesture'; field: string; phase: 'begin' | 'end' }
  | { t: 'type'; field: string; text: string }
  | { t: 'reset_trim'; field: string }
  | { t: 'reset_all_trims' }
  | { t: 'select_slot'; slot: number }
  | { t: 'prev_slot' }
  | { t: 'next_slot' }
  | { t: 'store' }
  | { t: 'store_here'; slot: number }
  | { t: 'rename'; slot: number; text: string }
  | { t: 'copy_slot'; from: number; to: number }
  | { t: 'import'; name: string; data: string }
  /** The browser could not read a picked or dropped file; the core raises "Could not read ‹file name›". */
  | { t: 'file_read_error'; name: string }
  | { t: 'open_file' }
  | { t: 'export'; what: 'bank' | 'registration' }
  | { t: 'key'; note: number; on: boolean }
  | { t: 'footswitch' }
  | { t: 'release_keys' }
  | { t: 'devices' }
  | { t: 'midi_enable'; id: string; enabled: boolean };

// ---------------------------------------------------------------------------------------------------------------
// core (and, for midi_inputs, the web page) → UI

/** One param as the core describes it (§12 "Fields"). */
export interface ParamState {
  value: number;
  /** Tooltip (knobs, drawbars, buttons), "Shown as" (trims), label (settings); "" where none. */
  display: string;
  /** "v shown and typed" text that pre-fills a type-in field; "" where typing is not offered. */
  typed: string;
  /** Selectors only: the four button tooltips, DRAWBAR, I, II, III. */
  buttons?: string[];
}

export interface StatusItem {
  kind: StatusKind;
  text: string;
}

export type HostMessage =
  | {
      t: 'snapshot';
      platform: Build;
      params: Record<string, ParamState>;
      edited: boolean;
      slot: number;
      panel_name: string;
      slots: string[];
      status: StatusItem[];
      notice?: string;
    }
  | ({ t: 'param'; field: string } & ParamState)
  | { t: 'edited'; value: boolean }
  | { t: 'slot'; slot: number }
  | { t: 'slot_name'; slot: number; name: string }
  | { t: 'panel_name'; name: string }
  | { t: 'notice'; text: string }
  | { t: 'status'; items: StatusItem[] }
  | { t: 'download'; name: string; text: string }
  | { t: 'midi_inputs'; available: boolean; inputs: MidiInput[] };

const isObj = (x: unknown): x is Record<string, unknown> => typeof x === 'object' && x !== null && !Array.isArray(x);
const isInt = (x: unknown): x is number => typeof x === 'number' && Number.isInteger(x);
const isStr = (x: unknown): x is string => typeof x === 'string';
const isBool = (x: unknown): x is boolean => typeof x === 'boolean';
const STATUS_KINDS: readonly string[] = ['not_saved', 'no_audio', 'save_failed'];

function parseParam(x: unknown): ParamState | null {
  if (!isObj(x) || !isInt(x.value)) return null;
  const p: ParamState = { value: x.value, display: isStr(x.display) ? x.display : '', typed: isStr(x.typed) ? x.typed : '' };
  if (Array.isArray(x.buttons) && x.buttons.every(isStr)) p.buttons = x.buttons as string[];
  return p;
}

function parseStatus(x: unknown): StatusItem[] | null {
  if (!Array.isArray(x)) return null;
  return x.filter((s): s is StatusItem => isObj(s) && isStr(s.kind) && STATUS_KINDS.includes(s.kind) && isStr(s.text));
}

function parseMidiInputs(x: unknown): MidiInput[] | null {
  if (!Array.isArray(x)) return null;
  return x
    .filter((i) => isObj(i) && isStr(i.id) && isStr(i.name) && isBool(i.enabled))
    .map((i) => ({ id: i.id as string, name: i.name as string, enabled: i.enabled as boolean }));
}

function decodeOne(x: unknown): HostMessage | null {
  if (!isObj(x) || !isStr(x.t)) return null;
  switch (x.t) {
    case 'snapshot': {
      if (!['standalone', 'plugin', 'web'].includes(x.platform as string)) return null;
      if (!isObj(x.params) || !isInt(x.slot) || !isStr(x.panel_name) || !isBool(x.edited)) return null;
      if (!Array.isArray(x.slots) || !x.slots.every(isStr)) return null;
      const params: Record<string, ParamState> = {};
      for (const [k, v] of Object.entries(x.params)) {
        const p = parseParam(v);
        if (!p) return null;
        params[k] = p;
      }
      return {
        t: 'snapshot',
        platform: x.platform as Build,
        params,
        edited: x.edited,
        slot: x.slot,
        panel_name: x.panel_name,
        slots: x.slots as string[],
        status: parseStatus(x.status) ?? [],
        notice: isStr(x.notice) && x.notice !== '' ? x.notice : undefined,
      };
    }
    case 'param': {
      if (!isStr(x.field)) return null;
      const p = parseParam(x);
      return p ? { t: 'param', field: x.field, ...p } : null;
    }
    case 'edited':
      return isBool(x.value) ? { t: 'edited', value: x.value } : null;
    case 'slot':
      return isInt(x.slot) ? { t: 'slot', slot: x.slot } : null;
    case 'slot_name':
      return isInt(x.slot) && isStr(x.name) ? { t: 'slot_name', slot: x.slot, name: x.name } : null;
    case 'panel_name':
      return isStr(x.name) ? { t: 'panel_name', name: x.name } : null;
    case 'notice':
      return isStr(x.text) ? { t: 'notice', text: x.text } : null;
    case 'status': {
      const items = parseStatus(x.items);
      return items ? { t: 'status', items } : null;
    }
    case 'download':
      return isStr(x.name) && isStr(x.text) ? { t: 'download', name: x.name, text: x.text } : null;
    case 'midi_inputs': {
      const inputs = parseMidiInputs(x.inputs);
      return isBool(x.available) && inputs ? { t: 'midi_inputs', available: x.available, inputs } : null;
    }
    default:
      return null;
  }
}

/**
 * Decodes one transport payload: a JSON string (or an already-parsed object) holding one message or a
 * `{"t":"batch","m":[...]}` of messages. Malformed messages are dropped; the rest keep their order.
 */
export function decode(raw: unknown): HostMessage[] {
  let x = raw;
  if (isStr(x)) {
    try {
      x = JSON.parse(x);
    } catch {
      return [];
    }
  }
  if (isObj(x) && x.t === 'batch' && Array.isArray(x.m)) {
    return x.m.flatMap((m) => decode(m));
  }
  const one = decodeOne(x);
  return one ? [one] : [];
}

export function encode(msg: UiMessage): string {
  return JSON.stringify(msg);
}

/** File bytes travel as base64 (`import`). */
export function bytesToBase64(bytes: Uint8Array): string {
  let s = '';
  const CHUNK = 0x8000;
  for (let i = 0; i < bytes.length; i += CHUNK) s += String.fromCharCode(...bytes.subarray(i, i + CHUNK));
  return btoa(s);
}

export function base64ToBytes(b64: string): Uint8Array {
  const s = atob(b64);
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}
