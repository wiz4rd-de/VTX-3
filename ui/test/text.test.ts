import { describe, expect, it } from 'vitest';
import { displayValuePart, middleEllipsis } from '../src/text';
import { checkTheme, contrast, parseTokens } from '../scripts/contrast.mjs';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

describe('middle ellipsis (§5.4, §8)', () => {
  it('keeps names up to 40 characters', () => {
    const s = 'x'.repeat(40);
    expect(middleEllipsis(s)).toBe(s);
  });

  it('shortens longer names in the middle to 40 characters', () => {
    const s = 'abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJ.vtx3bank';
    const r = middleEllipsis(s);
    expect([...r]).toHaveLength(40);
    expect(r.startsWith('abcdefghijklmnopqrst')).toBe(true);
    expect(r.endsWith('ABCDEFGHIJ.vtx3bank')).toBe(true);
    expect(r).toContain('…');
  });

  it('counts code points', () => {
    expect(middleEllipsis('😀'.repeat(40))).toBe('😀'.repeat(40));
  });
});

describe('typed entry prefill', () => {
  it('takes the <v> of `<legend> <v> = <engine value>` from the core string', () => {
    expect(displayValuePart('Volume 7.9 = -2.1 dB', 'Volume')).toBe('7.9');
    expect(displayValuePart("Upper 8' 4 = -12.0 dB", "Upper 8'")).toBe('4');
    expect(displayValuePart('Tune +10.2 = +10.2 cents', 'Tune')).toBe('+10.2');
    expect(displayValuePart('', 'Tune')).toBe('');
  });
});

describe('AC-U3.1 contrast script', () => {
  it('AC-U3.1 --legend on --overlay and on --tooltip reach 4.5:1', () => {
    const css = readFileSync(fileURLToPath(new URL('../src/theme.css', import.meta.url)), 'utf8');
    const results = checkTheme(css);
    expect(results).toHaveLength(2);
    for (const r of results) expect(r.ok, `${r.fg} on ${r.bg}`).toBe(true);
  });

  it('theme.css holds exactly the §11 tokens', () => {
    const css = readFileSync(fileURLToPath(new URL('../src/theme.css', import.meta.url)), 'utf8');
    expect(parseTokens(css)).toEqual({
      '--body': '#141110',
      '--panel': '#2F2B29',
      '--wood': '#5E3220',
      '--overlay': '#262220',
      '--tooltip': '#0E0D0D',
      '--legend': '#ECE9E1',
      '--legend-dim': '#ABA69E',
      '--cap-grey': '#64605E',
      '--cap-ivory': '#E4E1D4',
      '--shaft': '#1D1C20',
      '--knob': '#151416',
      '--pointer': '#F2EFE8',
      '--led-on': '#FF2A3F',
      '--led-off': '#35100F',
    });
  });

  it('the contrast formula matches WCAG reference values', () => {
    expect(contrast('#000000', '#FFFFFF')).toBeCloseTo(21, 5);
    expect(contrast('#777777', '#FFFFFF')).toBeCloseTo(4.48, 2);
    const failing = checkTheme(':root { --legend: #555555; --overlay: #24221F; --tooltip: #0E0E0E; }');
    expect(failing.some((r) => !r.ok)).toBe(true);
  });
});
