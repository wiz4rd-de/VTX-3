import { describe, expect, it } from 'vitest';
import {
  Drag,
  WheelAccumulator,
  dragValue,
  drawbarKey,
  drawbarWheel,
  knobKey,
  knobWheel,
  toLogical,
  wheelDelta,
} from '../src/pointer';

const DOM_DELTA_LINE = 1;

describe('R-U1 drag law', () => {
  it('start + trunc(distance / px per unit), clamped', () => {
    expect(dragValue(64, 20, 2, 0, 127)).toBe(74);
    expect(dragValue(64, 21, 2, 0, 127)).toBe(74);
    expect(dragValue(64, -3, 2, 0, 127)).toBe(63); // trunc toward zero
    expect(dragValue(64, -1, 2, 0, 127)).toBe(64);
    expect(Object.is(dragValue(0, -1, 2, 0, 127), 0)).toBe(true);
    expect(dragValue(120, 40, 2, 0, 127)).toBe(127);
    expect(dragValue(3, -200, 2, 0, 127)).toBe(0);
  });

  it('distances are logical px: screen px divided by the scale', () => {
    expect(toLogical(40, 2)).toBe(20);
    expect(toLogical(10, 0.5)).toBe(20);
  });

  it('AC-U1.1 knob drag 20 px up is +10; Ctrl-drag 20 px up is +2', () => {
    const d = new Drag(50, 300, false, 'knob', 0, 127);
    expect(d.move(280, 1, false)).toBe(60);
    const f = new Drag(50, 300, true, 'knob', 0, 127);
    expect(f.move(280, 1, true)).toBe(52);
  });

  it('knob drag at 200 % scale: 40 screen px up = 20 logical px = +10', () => {
    const d = new Drag(50, 300, false, 'knob', 0, 127);
    expect(d.move(260, 2, false)).toBe(60);
    const h = new Drag(50, 300, false, 'knob', 0, 127);
    expect(h.move(290, 0.5, false)).toBe(60); // 10 screen px at 50 % = 20 logical px
  });

  it('knob drag downwards decreases', () => {
    const d = new Drag(50, 300, false, 'knob', 0, 127);
    expect(d.move(310, 1, false)).toBe(45);
  });

  it('AC-U1.1 drawbar drag 60 px down is +2 positions; upwards decreases; 1 position per 30 px', () => {
    const d = new Drag(3, 100, false, 'drawbar', 0, 8);
    expect(d.move(129, 1, false)).toBe(3);
    expect(d.move(130, 1, false)).toBe(4);
    expect(d.move(160, 1, false)).toBe(5);
    expect(d.move(40, 1, false)).toBe(1);
    expect(d.move(1000, 1, false)).toBe(8);
  });

  it('changing Ctrl/Cmd mid-drag rebases without a jump', () => {
    const d = new Drag(50, 300, false, 'knob', 0, 127);
    expect(d.move(290, 1, false)).toBe(55);
    expect(d.move(290, 1, true)).toBe(55); // pressing Ctrl does not move the value
    expect(d.move(282, 1, true)).toBe(56); // then 8 px per unit
    expect(d.move(282, 1, false)).toBe(56);
    expect(d.move(278, 1, false)).toBe(58);
  });

  it('modifiers do not affect drawbars', () => {
    const d = new Drag(0, 0, true, 'drawbar', 0, 8);
    expect(d.move(60, 1, true)).toBe(2);
  });
});

describe('R-U1 wheel', () => {
  it('line- and page-mode events are one notch each', () => {
    const w = new WheelAccumulator();
    expect(w.push(3, DOM_DELTA_LINE)).toBe(1);
    expect(w.push(-3, DOM_DELTA_LINE)).toBe(-1);
    expect(w.push(1, 2)).toBe(1);
    expect(w.push(0, DOM_DELTA_LINE)).toBe(0);
  });

  it('pixel mode counts one notch per 100 px of accumulated delta', () => {
    const w = new WheelAccumulator();
    expect(w.push(40, 0)).toBe(0);
    expect(w.push(40, 0)).toBe(0);
    expect(w.push(40, 0)).toBe(1); // 120: one notch, 20 kept
    expect(w.push(80, 0)).toBe(1); // 100
    expect(w.push(250, 0)).toBe(2); // 250: two notches, 50 kept
    expect(w.push(-100, 0)).toBe(-1); // reversing starts a new accumulation
    expect(w.push(-100, 0)).toBe(-1);
  });

  it('a mouse wheel notch of 100 px (Chromium) is exactly one notch', () => {
    const w = new WheelAccumulator();
    expect(w.push(-100, 0)).toBe(-1);
  });

  it('AC-U1.1 knob: one notch up +1, Shift + one notch up +10, down -1; clamped', () => {
    expect(knobWheel(64, -1, false, 0, 127)).toBe(65);
    expect(knobWheel(64, -1, true, 0, 127)).toBe(74);
    expect(knobWheel(64, 1, false, 0, 127)).toBe(63);
    expect(knobWheel(64, 1, true, 0, 127)).toBe(54);
    expect(knobWheel(125, -1, true, 0, 127)).toBe(127);
    expect(knobWheel(5, 1, true, 0, 127)).toBe(0);
  });

  it('drawbar: one notch down +1 position, up -1; clamped', () => {
    expect(drawbarWheel(4, 1, 0, 8)).toBe(5);
    expect(drawbarWheel(4, -1, 0, 8)).toBe(3);
    expect(drawbarWheel(8, 1, 0, 8)).toBe(8);
    expect(drawbarWheel(0, -2, 0, 8)).toBe(0);
  });

  it('Shift+wheel delivered as horizontal scrolling still counts', () => {
    expect(wheelDelta({ deltaX: -100, deltaY: 0, shiftKey: true })).toBe(-100);
    expect(wheelDelta({ deltaX: -100, deltaY: 0, shiftKey: false })).toBe(0);
    expect(wheelDelta({ deltaX: 5, deltaY: 30, shiftKey: true })).toBe(30);
  });
});

describe('R-U1a keys on focused controls', () => {
  it('knobs: Up/Right +1, Down/Left -1, Shift ±10, Home/End min/max', () => {
    expect(knobKey('ArrowUp', false, 64, 0, 127)).toBe(65);
    expect(knobKey('ArrowRight', false, 64, 0, 127)).toBe(65);
    expect(knobKey('ArrowDown', false, 64, 0, 127)).toBe(63);
    expect(knobKey('ArrowLeft', false, 64, 0, 127)).toBe(63);
    expect(knobKey('ArrowUp', true, 64, 0, 127)).toBe(74);
    expect(knobKey('ArrowDown', true, 64, 0, 127)).toBe(54);
    expect(knobKey('ArrowUp', true, 120, 0, 127)).toBe(127);
    expect(knobKey('Home', false, 64, 0, 127)).toBe(0);
    expect(knobKey('End', false, 64, 0, 127)).toBe(127);
    expect(knobKey('KeyA', false, 64, 0, 127)).toBeNull();
  });

  it('AC-U1.1 drawbars: Down/Right +1, Up/Left -1, Home 0, End 8', () => {
    expect(drawbarKey('ArrowDown', 3, 0, 8)).toBe(4);
    expect(drawbarKey('ArrowRight', 3, 0, 8)).toBe(4);
    expect(drawbarKey('ArrowUp', 3, 0, 8)).toBe(2);
    expect(drawbarKey('ArrowLeft', 3, 0, 8)).toBe(2);
    expect(drawbarKey('ArrowDown', 8, 0, 8)).toBe(8);
    expect(drawbarKey('Home', 3, 0, 8)).toBe(0);
    expect(drawbarKey('End', 3, 0, 8)).toBe(8);
    expect(drawbarKey('Space', 3, 0, 8)).toBeNull();
  });
});
