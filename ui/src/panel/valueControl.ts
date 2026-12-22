// Pointer, wheel and keyboard handling shared by knobs and drawbars (R-U1, R-U1a). Values are sent to the core;
// the control redraws only when the core's change arrives in the store.

import type { AppContext } from '../ctx';
import { Drag, WheelAccumulator, drawbarKey, drawbarWheel, knobKey, knobWheel, wheelDelta } from '../pointer';

export interface ValueControlOptions {
  ctx: AppContext;
  /** Panel key (hover / typing / test id). */
  key: string;
  /** §4.6 parameter ID. */
  param: string;
  kind: 'knob' | 'drawbar';
  min: number;
  max: number;
}

export class ValueControl {
  private drag: Drag | null = null;
  private readonly wheel = new WheelAccumulator();

  constructor(private readonly o: ValueControlOptions) {}

  private send(v: number): void {
    const { inflight, actions } = this.o.ctx;
    if (v === inflight.base(this.o.param)) return;
    inflight.sent(this.o.param, v);
    actions.setParam(this.o.param, v);
  }

  pointerdown = (e: PointerEvent): void => {
    if (e.button !== 0 || this.o.ctx.ui.typing === this.o.key) return;
    const el = e.currentTarget as HTMLElement;
    e.preventDefault();
    el.focus();
    el.setPointerCapture(e.pointerId);
    const { inflight, actions, ui } = this.o.ctx;
    this.drag = new Drag(inflight.base(this.o.param), e.clientY, e.ctrlKey || e.metaKey, this.o.kind, this.o.min, this.o.max);
    actions.beginGesture(this.o.param);
    ui.dragging = this.o.key;
  };

  pointermove = (e: PointerEvent): void => {
    if (!this.drag) return;
    this.send(this.drag.move(e.clientY, this.o.ctx.ui.scale, e.ctrlKey || e.metaKey));
  };

  pointerup = (): void => {
    if (!this.drag) return;
    this.drag = null;
    this.o.ctx.actions.endGesture(this.o.param);
    this.o.ctx.ui.dragging = null;
  };

  wheelHandler = (e: WheelEvent): void => {
    e.preventDefault(); // consumed only over knobs and drawbars (R-U1)
    if (e.ctrlKey) return; // pinch-zoom gestures arrive as Ctrl+wheel; they are not notches
    const notches = this.wheel.push(wheelDelta(e), e.deltaMode);
    if (notches === 0) return;
    const base = this.o.ctx.inflight.base(this.o.param);
    const v =
      this.o.kind === 'knob'
        ? knobWheel(base, notches, e.shiftKey, this.o.min, this.o.max)
        : drawbarWheel(base, notches, this.o.min, this.o.max);
    this.send(v);
  };

  keydown = (e: KeyboardEvent): void => {
    if (e.altKey || e.ctrlKey || e.metaKey) return; // Alt+Left/Right are slot shortcuts (R-U2)
    const base = this.o.ctx.inflight.base(this.o.param);
    const v =
      this.o.kind === 'knob'
        ? knobKey(e.code, e.shiftKey, base, this.o.min, this.o.max)
        : drawbarKey(e.code, base, this.o.min, this.o.max);
    if (v === null) return;
    e.preventDefault();
    this.send(v);
  };

  dblclick = (e: MouseEvent): void => {
    e.preventDefault();
    this.o.ctx.ui.typing = this.o.key;
  };

  pointerenter = (anchorX: number, anchorY: number): void => {
    this.o.ctx.ui.hover = { key: this.o.key, x: anchorX, y: anchorY };
  };

  pointerleave = (): void => {
    const { ui } = this.o.ctx;
    if (ui.hover?.key === this.o.key) ui.hover = null;
  };
}
