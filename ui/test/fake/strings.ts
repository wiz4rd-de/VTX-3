// Test-only stand-in for the core's text functions (R-P3, §4.4 "Shown as"), so the fake core produces realistic
// strings. The real formatting lives in the core; the UI never uses this module.

import { FOOTAGES, TRIMS, paramInfo } from '../../src/model';
import { formatTrim, parseTrimText } from './trims';

/** §2 round: halves away from zero. */
export function round(x: number): number {
  return Math.sign(x) * Math.floor(Math.abs(x) + 0.5) + 0;
}

function fixed1(x: number): string {
  const r = round(x * 10) / 10;
  return r === 0 ? '0.0' : r.toFixed(1);
}

function signed1(x: number): string {
  const r = round(x * 10) / 10;
  if (r === 0) return '0.0';
  return (r > 0 ? '+' : '-') + Math.abs(r).toFixed(1);
}

const KNOB_SCALE = new Set(['g_volume', 'click', 'perc_vol', 'overdrive', 'bass', 'treble', 'perc_decay']);

export function shownValue(key: string, v: number): string {
  if (/^[ul]_\d+$/.test(key)) return String(v);
  if (key === 'g_tune') return signed1(((v - 64) * 50) / 64);
  if (KNOB_SCALE.has(key)) return fixed1(v / 12.7);
  return String(v);
}

function engineValue(key: string, v: number, lawTenths: number): string {
  if (/^[ul]_\d+$/.test(key)) return v === 0 ? 'off' : `${signed1((-lawTenths / 10) * (8 - v))} dB`;
  switch (key) {
    case 'g_volume':
    case 'click':
    case 'perc_vol':
      return v === 0 ? '-inf dB' : `${signed1(20 * Math.log10(v / 127))} dB`;
    case 'overdrive':
      return `${round(1000 * (1 - v / 127))} kOhm`;
    case 'bass':
    case 'treble':
      return `${signed1(12 * Math.max(-1, Math.min(1, (v - 64) / 63)))} dB`;
    case 'perc_decay': {
      const x = v / 127;
      const a = (10 ** (2 * x) - 1) / 99;
      const tau = 22e-6 * (4700 + 500000 * a);
      return tau < 1 ? `${round(tau * 1000)} ms` : `${(round(tau * 100) / 100).toFixed(2)} s`;
    }
    case 'g_tune':
      return `${signed1(((v - 64) * 50) / 64)} cents`;
    default:
      return String(v);
  }
}

const BUTTON_LEGEND: Record<string, string> = {
  perc_4: "4'",
  perc_223: "2 2/3'",
  rot_on: 'ROTARY ON',
  rot_fast: 'SLOW/FAST',
};

export function tooltip(key: string, v: number, lawTenths: number): string {
  if (key in BUTTON_LEGEND) {
    const state = key === 'rot_fast' ? (v ? 'FAST' : 'SLOW') : v ? 'on' : 'off';
    return `${BUTTON_LEGEND[key]}: ${state}`;
  }
  if (key === 'u_sel' || key === 'l_sel') return ['DRAWBAR', 'I', 'II', 'III'][v] ?? '';
  return `${paramInfo(key).name} ${shownValue(key, v)} = ${engineValue(key, v, lawTenths)}`;
}

export function selectorButtons(v: number): string[] {
  return ['DRAWBAR', 'I', 'II', 'III'].map((c, i) => `${c}: ${i === v ? 'selected' : 'off'}`);
}

export function settingDisplay(key: string, v: number): string {
  switch (key) {
    case 'mode':
      return v ? 'Dual' : 'Single';
    case 'rot_stereo':
      return v ? 'Stereo' : 'Mono';
    case 'top_filters':
      return v ? 'Gentle' : 'Original';
    case 'kbd_play':
      return v ? 'on' : 'off';
    case 'zoom':
      return v === 0 ? 'Fit' : `${v} %`;
    case 'ch_upper':
      return v === 0 ? 'ALL' : String(v);
    default:
      return String(v);
  }
}

const TRIM_FORMAT: Record<string, { decimals: number; unit: string }> = {
  trim_slow_low: { decimals: 2, unit: 'Hz' },
  trim_slow_high: { decimals: 2, unit: 'Hz' },
  trim_depth_low: { decimals: 0, unit: '%' },
  trim_depth_high: { decimals: 0, unit: '%' },
  trim_am: { decimals: 0, unit: '%' },
  trim_law: { decimals: 1, unit: 'dB/step' },
};

export function trimDisplay(key: string, steps: number): string {
  return formatTrim(steps, TRIM_FORMAT[key]);
}

/** Typed entry as the core parses it (R-U1, §5.5): the new value, or null for a non-number. */
export function parseTyped(key: string, text: string): number | null {
  const t = TRIMS.find((x) => x.id === key);
  if (t) return parseTrimText(text, { ...t, ...TRIM_FORMAT[key] });
  const s = text.trim();
  if (!/^[+-]?(\d+(\.\d*)?|\.\d+)$/.test(s)) return null;
  const x = Number(s);
  const info = paramInfo(key);
  if (key === 'g_tune') return Math.max(0, Math.min(127, round((x * 64) / 50) + 64));
  if (info.kind === 'drawbar') return Math.max(0, Math.min(8, round(x)));
  return Math.max(info.min, Math.min(info.max, round(x * 12.7)));
}

/** §4.3 name normalisation (test stand-in). */
export function normaliseName(raw: string): string {
  const bytes = new TextEncoder().encode(raw);
  let out = '';
  let i = 0;
  while (i < bytes.length && [...out].length < 12) {
    const b = bytes[i];
    let len = b < 0x80 ? 1 : b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 1;
    if (i + len > bytes.length) len = 1;
    out += len === 1 && b >= 0x20 && b <= 0x7e ? String.fromCharCode(b) : '?';
    i += len;
  }
  return out.replace(/ +$/, '');
}

/** Middle ellipsis of file names longer than 40 characters (core-side in the product). */
export function shortenFileName(name: string): string {
  const c = [...name];
  if (c.length <= 40) return name;
  return c.slice(0, 20).join('') + '…' + c.slice(c.length - 19).join('');
}

export const FOOTAGE_IDS = FOOTAGES.map((f) => f.id);
