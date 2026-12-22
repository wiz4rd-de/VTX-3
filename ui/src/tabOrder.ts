// The R-U3 Tab order model: registration bar, then the upper and the lower plate, left to right, inside each section in §5.2 order.
// The panel renders its DOM from the same data (layout.ts), so DOM order — and therefore Tab order — follows it.

import type { Mode } from './model';
import { BAR_CONTROLS, panelSections } from './layout';

/** data-testid keys of every focusable panel control, in Tab order. */
export function panelTabOrder(mode: Mode): string[] {
  const bar = BAR_CONTROLS.map((c) => `bar-${c.key}`);
  const panel = panelSections(mode).flatMap((s) => s.controls.map((c) => `ctl-${c.key}`));
  return [...bar, ...panel];
}

/** ARIA names of the panel controls in Tab order; the slot button's name depends on state and is passed in. */
export function panelTabNames(mode: Mode, slotName: string): string[] {
  const bar = BAR_CONTROLS.map((c) => c.aria ?? slotName);
  const panel = panelSections(mode).flatMap((s) => s.controls.map((c) => c.aria));
  return [...bar, ...panel];
}

/** Elements that take part in an overlay's focus trap. */
export const FOCUSABLE_SELECTOR =
  'button:not([disabled]), [href], input:not([disabled]), select:not([disabled]), textarea:not([disabled]), [tabindex]:not([tabindex="-1"])';

/**
 * Next element for Tab / Shift+Tab inside an overlay (focus trap, R-U3). `items` are the overlay's focusable
 * elements in DOM (reading) order; `current` is the index of the focused one, or -1.
 */
export function trapIndex(count: number, current: number, backwards: boolean): number {
  if (count === 0) return -1;
  if (current < 0) return backwards ? count - 1 : 0;
  return backwards ? (current - 1 + count) % count : (current + 1) % count;
}
