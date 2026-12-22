#!/usr/bin/env node
// AC-U3.1 (contrast part): parses ui/src/theme.css and asserts that the R-U3 text pairs reach at least 4.5:1
// (WCAG 2 contrast ratio): --legend on --overlay (overlay text) and --legend on --tooltip (tooltip text).

import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

export const PAIRS = [
  ['--legend', '--overlay'],
  ['--legend', '--tooltip'],
];
export const MIN_RATIO = 4.5;

/**
 * Custom properties of the :root block, name → `#RRGGBB`.
 * @param {string} css
 * @returns {Record<string, string>}
 */
export function parseTokens(css) {
  const root = /:root\s*\{([^}]*)\}/.exec(css);
  if (!root) throw new Error('theme.css has no :root block');
  /** @type {Record<string, string>} */
  const tokens = {};
  for (const m of root[1].matchAll(/(--[\w-]+)\s*:\s*([^;]+);/g)) tokens[m[1]] = m[2].trim();
  return tokens;
}

/** @param {number} c */
function channel(c) {
  const s = c / 255;
  return s <= 0.04045 ? s / 12.92 : ((s + 0.055) / 1.055) ** 2.4;
}

/** @param {string} hex */
export function luminance(hex) {
  const m = /^#([0-9a-f]{6})$/i.exec(hex);
  if (!m) throw new Error(`not a #RRGGBB colour: ${hex}`);
  const n = parseInt(m[1], 16);
  return 0.2126 * channel((n >> 16) & 255) + 0.7152 * channel((n >> 8) & 255) + 0.0722 * channel(n & 255);
}

/**
 * @param {string} a
 * @param {string} b
 */
export function contrast(a, b) {
  const [hi, lo] = [luminance(a), luminance(b)].sort((x, y) => y - x);
  return (hi + 0.05) / (lo + 0.05);
}

/**
 * Returns one result per pair; `ok` is false below 4.5:1.
 * @param {string} css
 * @returns {{ fg: string, bg: string, ratio: number, ok: boolean }[]}
 */
export function checkTheme(css) {
  const t = parseTokens(css);
  return PAIRS.map(([fg, bg]) => {
    if (!(fg in t) || !(bg in t)) throw new Error(`missing token ${fg in t ? bg : fg}`);
    const ratio = contrast(t[fg], t[bg]);
    return { fg, bg, ratio, ok: ratio >= MIN_RATIO };
  });
}

const themePath = fileURLToPath(new URL('../src/theme.css', import.meta.url));

if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1]) {
  const results = checkTheme(readFileSync(themePath, 'utf8'));
  let failed = false;
  for (const r of results) {
    const line = `AC-U3.1 contrast ${r.fg} on ${r.bg}: ${r.ratio.toFixed(2)}:1 (min ${MIN_RATIO}:1)`;
    console.log(`${r.ok ? 'PASS' : 'FAIL'} ${line}`);
    if (!r.ok) failed = true;
  }
  process.exit(failed ? 1 : 0);
}
