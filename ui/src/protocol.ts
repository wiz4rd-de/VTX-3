// The UI bridge protocol (docs/ARCHITECTURE.md "UI bridge protocol"): JSON objects tagged by "t". This module is
// the only place that knows message shapes; bridge.ts sends and applies them.

import type { Build } from './model';
import type { StatusKind } from './store.svelte';

// ---------------------------------------------------------------------------------------------------------------
// UI → core / host

export type UiMessage =
  | { t: 'hello' }
  | { t: 'set'; k: string; v: number }
  | { t: 'text'; k: string; s: string }
  | { t: 'gesture'; k: string; on: boolean }
  | { t: 'prev' }
  | { t: 'next' }
  | { t: 'select'; slot: number }
  | { t: 'store' }
  | { t: 'store_here'; slot: number }
  | { t: 'rename'; slot: number; s: string }
  | { t: 'copy'; from: number; to: number }
  | { t: 'open_file' }
  | { t: 'import'; name: string; data: string }
  | { t: 'read_error'; name: string }
  | { t: 'export_bank' }
  | { t: 'export_registration' }
  | { t: 'reset_trim'; k: string }
  | { t: 'reset_all_trims' }
  | { t: 'note'; note: number; on: boolean }
  | { t: 'footswitch' }
  | { t: 'release_keys' }
  | { t: 'devices' };

// ---------------------------------------------------------------------------------------------------------------
// core / host → UI

/** One param as the core describes it. */
export interface ParamMsg {
  k: string;
  v: number;
  /** Display string: tooltip (R-P3) for host params, "Shown as" for trims, setting display otherwise. */
  d?: string;
  /** Typed-entry initial text (R-P3 "v shown and typed"). */
  shown?: string;
  /** Selectors: tooltip of each of the four buttons (`II: selected`). */
  buttons?: string[];
}

export type HostMessage =
  | {
      t: 'snapshot';
      platform: Build;
      params: ParamMsg[];
      slot: number;
      name: string;
      edited: boolean;
      names: string[];
      notice?: string;
      status?: { kind: StatusKind; s: string }[];
    }
  | ({ t: 'param' } & ParamMsg)
  | { t: 'edited'; v: boolean }
  | { t: 'slot'; v: number }
  | { t: 'name'; s: string }
  | { t: 'slot_name'; slot: number; s: string }
  | { t: 'notice'; s: string }
  | { t: 'status'; kind: StatusKind; active: boolean; s: string }
  | { t: 'download'; name: string; data: string };

const isObj = (x: unknown): x is Record<string, unknown> => typeof x === 'object' && x !== null && !Array.isArray(x);
const isInt = (x: unknown): x is number => typeof x === 'number' && Number.isInteger(x);
const isStr = (x: unknown): x is string => typeof x === 'string';

function parseParam(x: unknown): ParamMsg | null {
  if (!isObj(x) || !isStr(x.k) || !isInt(x.v)) return null;
  const p: ParamMsg = { k: x.k, v: x.v };
  if (isStr(x.d)) p.d = x.d;
  if (isStr(x.shown)) p.shown = x.shown;
  if (Array.isArray(x.buttons) && x.buttons.every(isStr)) p.buttons = x.buttons as string[];
  return p;
}

/** Validates an incoming message; anything malformed is null and ignored. Strings are accepted as JSON text. */
export function decode(raw: unknown): HostMessage | null {
  let x = raw;
  if (isStr(x)) {
    try {
      x = JSON.parse(x);
    } catch {
      return null;
    }
  }
  if (!isObj(x) || !isStr(x.t)) return null;
  switch (x.t) {
    case 'snapshot': {
      if (!['standalone', 'plugin', 'web'].includes(x.platform as string)) return null;
      if (!Array.isArray(x.params) || !isInt(x.slot) || !isStr(x.name) || typeof x.edited !== 'boolean') return null;
      if (!Array.isArray(x.names) || !x.names.every(isStr)) return null;
      const params = x.params.map(parseParam);
      if (params.some((p) => p === null)) return null;
      const status = Array.isArray(x.status)
        ? x.status.filter((s): s is { kind: StatusKind; s: string } => isObj(s) && isStr(s.kind) && isStr(s.s))
        : undefined;
      return {
        t: 'snapshot',
        platform: x.platform as Build,
        params: params as ParamMsg[],
        slot: x.slot,
        name: x.name,
        edited: x.edited,
        names: x.names as string[],
        notice: isStr(x.notice) ? x.notice : undefined,
        status,
      };
    }
    case 'param': {
      const p = parseParam(x);
      return p ? { t: 'param', ...p } : null;
    }
    case 'edited':
      return typeof x.v === 'boolean' ? { t: 'edited', v: x.v } : null;
    case 'slot':
      return isInt(x.v) ? { t: 'slot', v: x.v } : null;
    case 'name':
      return isStr(x.s) ? { t: 'name', s: x.s } : null;
    case 'slot_name':
      return isInt(x.slot) && isStr(x.s) ? { t: 'slot_name', slot: x.slot, s: x.s } : null;
    case 'notice':
      return isStr(x.s) ? { t: 'notice', s: x.s } : null;
    case 'status':
      return isStr(x.kind) && typeof x.active === 'boolean' && isStr(x.s)
        ? { t: 'status', kind: x.kind as StatusKind, active: x.active, s: x.s }
        : null;
    case 'download':
      return isStr(x.name) && isStr(x.data) ? { t: 'download', name: x.name, data: x.data } : null;
    default:
      return null;
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Byte payloads (file import, web export) travel as base64.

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

// ---------------------------------------------------------------------------------------------------------------
// Desktop: JUCE native-integration event IDs (UI → native, native → UI).

export const JUCE_EVENT_TO_NATIVE = 'vcx3_ui';
export const JUCE_EVENT_TO_UI = 'vcx3_core';
