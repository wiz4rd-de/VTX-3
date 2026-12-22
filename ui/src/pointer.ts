// R-U1 pointer laws and R-U1a keyboard steps, as pure functions. All distances are logical px (§5.1): screen
// (CSS) px divided by the current canvas scale.

import { clamp } from './model';

/** Knob drag: 1 unit per 2 logical px; with Ctrl/Cmd 1 unit per 8 px. Upwards increases. */
export const KNOB_PX_PER_UNIT = 2;
export const KNOB_FINE_PX_PER_UNIT = 8;
/** Drawbar drag: 1 position per 20 logical px, the drawn travel, so the cap follows the pointer. Downwards increases. */
export const DRAWBAR_PX_PER_UNIT = 20;
/** Pixel-mode wheel / trackpad: one notch per 100 px of accumulated delta. */
export const WHEEL_PX_PER_NOTCH = 100;

export function toLogical(screenPx: number, scale: number): number {
  return screenPx / scale;
}

/** `start value + trunc(distance / px per unit)`, clamped (R-U1). */
export function dragValue(start: number, distance: number, pxPerUnit: number, min: number, max: number): number {
  // `+ 0` turns a -0 from trunc into 0.
  return clamp(start + Math.trunc(distance / pxPerUnit) + 0, min, max);
}

export interface DragAxis {
  /** +1 when moving the pointer upwards increases the value (knobs), -1 when downwards does (drawbars). */
  upSign: 1 | -1;
}

/**
 * One drag gesture. The value is always computed from the value and pointer position at the (re)base point, so
 * rounding never accumulates. A change of the fine modifier rebases at the current position so the value does
 * not jump when Ctrl/Cmd is pressed or released mid-drag.
 */
export class Drag {
  private startValue: number;
  private startY: number;
  private fine: boolean;

  constructor(
    value: number,
    screenY: number,
    fine: boolean,
    private readonly kind: 'knob' | 'drawbar',
    private readonly min: number,
    private readonly max: number,
  ) {
    this.startValue = value;
    this.startY = screenY;
    this.fine = fine;
  }

  private pxPerUnit(): number {
    if (this.kind === 'drawbar') return DRAWBAR_PX_PER_UNIT;
    return this.fine ? KNOB_FINE_PX_PER_UNIT : KNOB_PX_PER_UNIT;
  }

  private valueAt(screenY: number, scale: number): number {
    const moved = toLogical(screenY - this.startY, scale); // positive = downwards
    const distance = this.kind === 'knob' ? -moved : moved;
    return dragValue(this.startValue, distance, this.pxPerUnit(), this.min, this.max);
  }

  /** The value for the pointer at `screenY` (CSS px) with the canvas at `scale`. */
  move(screenY: number, scale: number, fine: boolean): number {
    if (this.kind === 'knob' && fine !== this.fine) {
      this.startValue = this.valueAt(screenY, scale);
      this.startY = screenY;
      this.fine = fine;
    }
    return this.valueAt(screenY, scale);
  }
}

/** WheelEvent.deltaMode values. */
export const DOM_DELTA_PIXEL = 0;

/**
 * Converts wheel events into notches. Line- and page-mode events are one notch each; pixel-mode deltas (trackpads,
 * high-resolution wheels) are accumulated and yield one notch per 100 px, keeping the remainder.
 * The returned count is positive for wheel-down (deltaY > 0).
 */
export class WheelAccumulator {
  private acc = 0;

  push(delta: number, deltaMode: number): number {
    if (delta === 0) return 0;
    if (deltaMode !== DOM_DELTA_PIXEL) {
      this.acc = 0;
      return delta > 0 ? 1 : -1;
    }
    if (this.acc !== 0 && Math.sign(this.acc) !== Math.sign(delta)) this.acc = 0;
    this.acc += delta;
    const notches = Math.trunc(this.acc / WHEEL_PX_PER_NOTCH);
    this.acc -= notches * WHEEL_PX_PER_NOTCH;
    return notches + 0;
  }

  reset(): void {
    this.acc = 0;
  }
}

/**
 * The vertical delta of a wheel event. With Shift held, several platforms deliver a vertical wheel as horizontal
 * scrolling, so deltaX stands in when deltaY is zero.
 */
export function wheelDelta(e: { deltaX: number; deltaY: number; shiftKey: boolean }): number {
  if (e.deltaY !== 0) return e.deltaY;
  return e.shiftKey ? e.deltaX : 0;
}

/** Knob wheel: one notch up +1, down -1; Shift ±10. `notches` > 0 means wheel-down. */
export function knobWheel(value: number, notches: number, shift: boolean, min: number, max: number): number {
  return clamp(value - notches * (shift ? 10 : 1), min, max);
}

/** Drawbar wheel: one notch down +1 position, up -1. */
export function drawbarWheel(value: number, notches: number, min: number, max: number): number {
  return clamp(value + notches, min, max);
}

/** R-U1a on a focused knob. Returns the new value, or null when the key is not a knob key. */
export function knobKey(code: string, shift: boolean, value: number, min: number, max: number): number | null {
  const step = shift ? 10 : 1;
  switch (code) {
    case 'ArrowUp':
    case 'ArrowRight':
      return clamp(value + step, min, max);
    case 'ArrowDown':
    case 'ArrowLeft':
      return clamp(value - step, min, max);
    case 'Home':
      return min;
    case 'End':
      return max;
    default:
      return null;
  }
}

/** R-U1a on a focused drawbar. Returns the new position, or null when the key is not a drawbar key. */
export function drawbarKey(code: string, value: number, min: number, max: number): number | null {
  switch (code) {
    case 'ArrowDown':
    case 'ArrowRight':
      return clamp(value + 1, min, max);
    case 'ArrowUp':
    case 'ArrowLeft':
      return clamp(value - 1, min, max);
    case 'Home':
      return min;
    case 'End':
      return max;
    default:
      return null;
  }
}
