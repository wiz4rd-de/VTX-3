import { describe, expect, it } from 'vitest';
import { baseName, displayValuePart, middleEllipsis } from '../src/text';
import { checkTheme, contrast, parseTokens } from '../scripts/contrast.mjs';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

describe('middle ellipsis (§5.4, §8)', () => {
  it('keeps names up to 40 characters', () => {
    const s = 'x'.repeat(40);
    expect(middleEllipsis(s)).toBe(s);
  });

  it('shortens longer names in the middle to 40 characters', () => {
    const s = 'abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJ.vcx3bank';
    const r = middleEllipsis(s);
    expect([...r]).toHaveLength(40);
    expect(r.startsWith('abcdefghijklmnopqrst')).toBe(true);
    expect(r.endsWith('ABCDEFGHIJ.vcx3bank')).toBe(true);
    expect(r).toContain('…');
  });

  it('counts code points', () => {
    expect(middleEllipsis('😀'.repeat(40))).toBe('😀'.repeat(40));
  });

  it('baseName drops the directory', () => {
    expect(baseName('/a/b/c.vcx3')).toBe('c.vcx3');
    expect(baseName('C:\\x\\y.vcx3bank')).toBe('y.vcx3bank');
    expect(baseName('z.vcx3')).toBe('z.vcx3');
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
      '--body': '#1A1816',
      '--panel': '#151515',
      '--wood': '#5A3A22',
      '--overlay': '#24221F',
      '--tooltip': '#0E0E0E',
      '--legend': '#ECE8DC',
      '--legend-dim': '#A9A49A',
      '--cap-brown': '#6B3F26',
      '--cap-ivory': '#E9E2CE',
      '--shaft': '#C9C9C6',
      '--knob': '#101010',
      '--knob-rim': '#B8B8B4',
      '--pointer': '#ECE8DC',
      '--button': '#2A2A2A',
      '--led-on': '#FF3B2F',
      '--led-off': '#3A1512',
    });
  });

  it('the contrast formula matches WCAG reference values', () => {
    expect(contrast('#000000', '#FFFFFF')).toBeCloseTo(21, 5);
    expect(contrast('#777777', '#FFFFFF')).toBeCloseTo(4.48, 2);
    const failing = checkTheme(':root { --legend: #555555; --overlay: #24221F; --tooltip: #0E0E0E; }');
    expect(failing.some((r) => !r.ok)).toBe(true);
  });
});
