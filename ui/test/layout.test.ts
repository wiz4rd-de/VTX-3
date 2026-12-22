import { describe, expect, it } from 'vitest';
import { BOXES, DRAWBAR_CAP_H, DRAWBAR_REST, DRAWBAR_STEP, DRAWBAR_TRAVEL, DRAWBAR_W, STEP_Y, canvasW, fitScale, overlayW, panelRight, panelSections } from '../src/layout';
import { DRAWBAR_PX_PER_UNIT } from '../src/pointer';
import { panelTabNames, panelTabOrder, trapIndex } from '../src/tabOrder';
import { FOOTAGES, PARAMS } from '../src/model';

const UPPER = ["16'", "5 1/3'", "8'", "4'", "2 2/3'", "2'", "1 3/5'", "1 1/3'", "1'"].map((f) => `Upper ${f}`);
const LOWER = UPPER.map((n) => n.replace('Upper', 'Lower'));
const SEL = ['I', 'II', 'III', 'DRAWBAR'];
const TONE = ['Tune', 'Overdrive', 'Bass', 'Treble', 'Percussion volume', 'Percussion decay'];
const LOWER_PLATE = ['Volume', 'Key click', '4′', '2⅔′'];

describe('R-U3 Tab order model', () => {
  it('AC-U3.1 Single: registration bar, then the upper and the lower plate, left to right', () => {
    expect(panelTabNames('single', '1 INIT')).toEqual([
      '◀',
      '▶',
      '1 INIT',
      'STORE',
      'MANAGER',
      'SETTINGS',
      ...TONE,
      ...UPPER,
      ...LOWER_PLATE,
      ...SEL,
      'ROTARY ON',
      'SLOW/FAST',
    ]);
  });

  it('AC-U3.1 Dual adds the lower drawbars after the upper ones and the lower selector after the upper one', () => {
    expect(panelTabNames('dual', '12 GOSPEL').slice(6)).toEqual([
      ...TONE,
      ...UPPER,
      ...LOWER,
      ...LOWER_PLATE,
      ...SEL,
      ...SEL,
      'ROTARY ON',
      'SLOW/FAST',
    ]);
  });

  it('every control appears once and test ids are unique', () => {
    for (const mode of ['single', 'dual'] as const) {
      const ids = panelTabOrder(mode);
      expect(new Set(ids).size).toBe(ids.length);
    }
  });

  it('the lower manual has controls only in Dual (AC-P1.1)', () => {
    const lower = (m: 'single' | 'dual') =>
      panelSections(m).flatMap((s) => s.controls.filter((c) => c.param.startsWith('l_')));
    expect(lower('single')).toHaveLength(0);
    expect(lower('dual')).toHaveLength(13);
  });

  it('every panel control is bound to a §4.6 parameter, and every parameter has a control in Dual (R-P1)', () => {
    const params = new Set(panelSections('dual').flatMap((s) => s.controls.map((c) => c.param)));
    expect([...params].sort()).toEqual(PARAMS.map((p) => p.id).sort());
  });

  it('printed group legends: UPPER/LOWER only in Dual', () => {
    const legends = (m: 'single' | 'dual') => panelSections(m).flatMap((s) => s.legends.map((l) => l.text));
    expect(legends('single')).toEqual(['PERCUSSION', 'PRESET', 'DRAWBARS', 'ROTARY EFFECT']);
    expect(legends('dual')).toEqual([
      'UPPER',
      'LOWER',
      'PERCUSSION',
      'PRESET',
      'DRAWBARS',
      'PRESET',
      'DRAWBARS',
      'ROTARY EFFECT',
    ]);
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
  it('every control lies inside its section box and on the panel plate', () => {
    for (const mode of ['single', 'dual'] as const) {
      for (const s of panelSections(mode)) {
        expect(s.box.x + s.box.w, s.id).toBeLessThanOrEqual(panelRight(mode));
        for (const c of s.controls) {
          expect(c.cx, c.key).toBeGreaterThanOrEqual(s.box.x);
          expect(c.cx, c.key).toBeLessThanOrEqual(s.box.x + s.box.w);
          expect(c.cy, c.key).toBeGreaterThanOrEqual(s.box.y);
          expect(c.cy, c.key).toBeLessThanOrEqual(s.box.y + s.box.h);
        }
      }
    }
  });

  it('drawbars are 45 px wide with 160 px travel, 20 px per position as in R-U1, on the upper plate when pulled out', () => {
    expect(DRAWBAR_W).toBe(45);
    expect(DRAWBAR_TRAVEL).toBe(160);
    expect(DRAWBAR_STEP).toBe(20);
    expect(DRAWBAR_PX_PER_UNIT).toBe(DRAWBAR_STEP);
    for (const id of ['upper', 'lower'] as const) {
      const bars = panelSections('dual').find((s) => s.id === id)!.controls;
      expect(bars).toHaveLength(9);
      for (const b of bars) {
        expect(b.cx - DRAWBAR_W / 2).toBeGreaterThanOrEqual(BOXES[id].x);
        expect(b.cx + DRAWBAR_W / 2).toBeLessThanOrEqual(BOXES[id].x + BOXES[id].w);
        expect(b.cy + DRAWBAR_REST + DRAWBAR_TRAVEL + DRAWBAR_CAP_H).toBeLessThan(STEP_Y);
      }
    }
  });

  it('cap colours per §5.2', () => {
    expect(FOOTAGES.filter((f) => f.cap === 'grey').map((f) => f.id)).toEqual(['16', '513', '223', '135', '113']);
    expect(FOOTAGES.filter((f) => f.cap === 'ivory').map((f) => f.id)).toEqual(['8', '4', '2', '1']);
  });
});

describe('§5.1 / §4.4 scale', () => {
  it('the canvas is 852 px wide in Single and 1400 px in Dual; overlays fit into it', () => {
    expect(canvasW('single')).toBe(852);
    expect(canvasW('dual')).toBe(1400);
    expect(overlayW('single')).toBe(820);
    expect(overlayW('dual')).toBe(900);
  });

  it('desktop fits the canvas of the mode uniformly, clamped to 50–200 %', () => {
    expect(fitScale(1400, 480, 'standalone', 0, 'dual')).toBe(1);
    expect(fitScale(852, 480, 'standalone', 0, 'single')).toBe(1);
    expect(fitScale(2800, 960, 'plugin', 0, 'dual')).toBe(2);
    expect(fitScale(1704, 960, 'plugin', 0, 'single')).toBe(2);
    expect(fitScale(5000, 960, 'plugin', 0, 'dual')).toBe(2);
    expect(fitScale(1400, 960, 'standalone', 0, 'dual')).toBe(1); // letterbox top and bottom
    expect(fitScale(852, 480, 'plugin', 0, 'dual')).toBeCloseTo(852 / 1400); // a host that kept the Single window
    expect(fitScale(700, 240, 'standalone', 0, 'dual')).toBe(0.5);
    expect(fitScale(1050, 800, 'standalone', 0, 'dual')).toBe(0.75);
  });

  it('web: stops at 50 % (the page scrolls); a percentage caps the scale; Fit fits', () => {
    expect(fitScale(300, 200, 'web', 0, 'dual')).toBe(0.5);
    expect(fitScale(2800, 960, 'web', 0, 'dual')).toBe(2);
    expect(fitScale(2800, 960, 'web', 120, 'dual')).toBe(1.2);
    expect(fitScale(1050, 960, 'web', 120, 'dual')).toBe(0.75);
    expect(fitScale(2800, 960, 'web', 50, 'dual')).toBe(0.5);
  });

  it('web: Single has the same scale as Dual, so the panel gets narrower; below 100 % it uses the free width', () => {
    expect(fitScale(1400, 900, 'web', 0, 'single')).toBe(1);
    expect(fitScale(2100, 1200, 'web', 0, 'single')).toBe(1.5);
    expect(fitScale(1050, 900, 'web', 0, 'single')).toBe(1);
    expect(fitScale(639, 900, 'web', 0, 'single')).toBe(0.75);
    expect(fitScale(1050, 900, 'web', 80, 'single')).toBe(0.8);
  });

  it('desktop ignores the zoom percentage (the window carries it)', () => {
    expect(fitScale(2800, 960, 'standalone', 100, 'dual')).toBe(2);
  });
});
