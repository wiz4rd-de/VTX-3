import { describe, expect, it } from 'vitest';
import { BOXES, DRAWBAR_STEP, DRAWBAR_TRAVEL, DRAWBAR_W, fitScale, panelSections } from '../src/layout';
import { panelTabNames, panelTabOrder, trapIndex } from '../src/tabOrder';
import { FOOTAGES, PARAMS } from '../src/model';

const UPPER = ["16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'", "1'"].map((f) => `Upper ${f}`);
const LOWER = UPPER.map((n) => n.replace('Upper', 'Lower'));
const SEL = ['DRAWBAR', 'I', 'II', 'III'];

describe('R-U3 Tab order model', () => {
  it('AC-U3.1 Single: registration bar, then sections left to right in §5.2 order', () => {
    expect(panelTabNames('single', '1 INIT')).toEqual([
      '◀',
      '▶',
      '1 INIT',
      'STORE',
      'MANAGER',
      'SETTINGS',
      'Tune',
      'Volume',
      'Bass',
      'Treble',
      'Overdrive',
      'Key click',
      '4′',
      '2⅔′',
      'Percussion volume',
      'Percussion decay',
      ...UPPER,
      ...SEL,
      'ROTARY ON',
      'SLOW/FAST',
    ]);
  });

  it('AC-U3.1 Dual adds the lower drawbars and selector between Upper and Rotary', () => {
    const names = panelTabNames('dual', '12 GOSPEL');
    const upperEnd = names.indexOf('III');
    expect(names.slice(upperEnd + 1, upperEnd + 14)).toEqual([...LOWER, ...SEL]);
    expect(names.slice(-2)).toEqual(['ROTARY ON', 'SLOW/FAST']);
    expect(names).toHaveLength(6 + 2 + 4 + 4 + 13 + 13 + 2);
  });

  it('every control appears once and test ids are unique', () => {
    for (const mode of ['single', 'dual'] as const) {
      const ids = panelTabOrder(mode);
      expect(new Set(ids).size).toBe(ids.length);
    }
  });

  it('the Lower section has controls only in Dual (AC-P1.1)', () => {
    const lower = (m: 'single' | 'dual') => panelSections(m).find((s) => s.id === 'lower')!;
    expect(lower('single').controls).toHaveLength(0);
    expect(lower('dual').controls).toHaveLength(13);
  });

  it('every panel control is bound to a §4.6 parameter, and every parameter has a control in Dual (R-P1)', () => {
    const params = new Set(panelSections('dual').flatMap((s) => s.controls.map((c) => c.param)));
    expect([...params].sort()).toEqual(PARAMS.map((p) => p.id).sort());
  });

  it('headers: UPPER/LOWER only in Dual', () => {
    const header = (m: 'single' | 'dual', id: string) => panelSections(m).find((s) => s.id === id)!.header;
    expect(header('single', 'upper')).toBeNull();
    expect(header('dual', 'upper')).toBe('UPPER');
    expect(header('dual', 'lower')).toBe('LOWER');
  });

  it('focus trap wraps in both directions', () => {
    expect(trapIndex(5, 4, false)).toBe(0);
    expect(trapIndex(5, 0, true)).toBe(4);
    expect(trapIndex(5, -1, false)).toBe(0);
    expect(trapIndex(5, -1, true)).toBe(4);
    expect(trapIndex(0, -1, false)).toBe(-1);
  });
});

describe('§5.2 geometry', () => {
  it('every control lies inside its section box', () => {
    for (const s of panelSections('dual')) {
      for (const c of s.controls) {
        expect(c.cx, c.key).toBeGreaterThanOrEqual(s.box.x);
        expect(c.cx, c.key).toBeLessThanOrEqual(s.box.x + s.box.w);
        expect(c.cy, c.key).toBeGreaterThanOrEqual(s.box.y);
        expect(c.cy, c.key).toBeLessThanOrEqual(s.box.y + s.box.h);
      }
    }
  });

  it('drawbars are 28 px wide with 240 px travel, 30 px per position, fully inside the box when pulled out', () => {
    expect(DRAWBAR_W).toBe(28);
    expect(DRAWBAR_TRAVEL).toBe(240);
    expect(DRAWBAR_STEP).toBe(30);
    const upper = panelSections('single').find((s) => s.id === 'upper')!;
    const bars = upper.controls.filter((c) => c.kind === 'drawbar');
    expect(bars).toHaveLength(9);
    for (const b of bars) {
      expect(b.cx - DRAWBAR_W / 2).toBeGreaterThanOrEqual(BOXES.upper.x);
      expect(b.cx + DRAWBAR_W / 2).toBeLessThanOrEqual(BOXES.upper.x + BOXES.upper.w);
      expect(b.cy + DRAWBAR_TRAVEL + 40).toBeLessThan(BOXES.upper.y + BOXES.upper.h);
    }
  });

  it('cap colours per §5.2', () => {
    expect(FOOTAGES.filter((f) => f.cap === 'brown').map((f) => f.id)).toEqual(['16', '513', '223', '135', '113']);
    expect(FOOTAGES.filter((f) => f.cap === 'ivory').map((f) => f.id)).toEqual(['8', '4', '2', '1']);
  });
});

describe('§5.1 / §4.4 scale', () => {
  it('fits uniformly, clamped to 50–200 %', () => {
    expect(fitScale(1400, 480, 'standalone', 0)).toBe(1);
    expect(fitScale(2800, 960, 'plugin', 0)).toBe(2);
    expect(fitScale(5000, 960, 'plugin', 0)).toBe(2);
    expect(fitScale(1400, 960, 'standalone', 0)).toBe(1); // letterbox top and bottom
    expect(fitScale(700, 240, 'standalone', 0)).toBe(0.5);
    expect(fitScale(1050, 800, 'standalone', 0)).toBe(0.75);
  });

  it('web: stops at 50 % (the page scrolls); a percentage caps the scale; Fit fits', () => {
    expect(fitScale(300, 200, 'web', 0)).toBe(0.5);
    expect(fitScale(2800, 960, 'web', 0)).toBe(2);
    expect(fitScale(2800, 960, 'web', 120)).toBe(1.2);
    expect(fitScale(1050, 960, 'web', 120)).toBe(0.75);
    expect(fitScale(2800, 960, 'web', 50)).toBe(0.5);
  });

  it('desktop ignores the zoom percentage (the window carries it)', () => {
    expect(fitScale(2800, 960, 'standalone', 100)).toBe(2);
  });
});
