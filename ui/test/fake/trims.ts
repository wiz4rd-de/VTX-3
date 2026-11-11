// Test-only stand-in for the core's trim text (§4.4 "Shown as", §5.5 typed values).

export interface TrimFormat {
  decimals: number;
  unit: string;
}

/** The §4.4 "Shown as" text: `0.70 Hz`, `100 %`, `3.0 dB/step`. */
export function formatTrim(steps: number, t: TrimFormat): string {
  return `${(steps / 10 ** t.decimals).toFixed(t.decimals)} ${t.unit}`;
}

/**
 * A typed value rounded to the nearest step (halves away from zero), then clamped; null for a non-number. The unit,
 * or a leading part of it, may follow the number. Rounding is digit-wise, so 0.835 Hz goes to 0.84.
 */
export function parseTrimText(text: string, t: TrimFormat & { min: number; max: number }): number | null {
  const m = /^\s*([+-]?)(\d*)(?:\.(\d*))?\s*([^\d\s.+-][^\d]*)?\s*$/.exec(text);
  if (!m) return null;
  const [, sign, int = '', frac = '', unit] = m;
  if (int === '' && frac === '') return null;
  if (unit !== undefined && !t.unit.toLowerCase().startsWith(unit.trim().toLowerCase())) return null;
  const d = t.decimals;
  let steps = Number(int || '0') * 10 ** d + Number((frac + '0'.repeat(d)).slice(0, d) || '0');
  if (frac.length > d && Number(frac[d]) >= 5) steps += 1;
  if (sign === '-') steps = -steps;
  return Math.min(t.max, Math.max(t.min, steps)) + 0;
}
