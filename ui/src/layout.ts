// The fixed 1400 × 480 logical-px layout of SPEC §5.1/§5.2 and the scale-to-fit rule.

import type { Build, Mode } from './model';
import { FOOTAGES, SELECTOR_CHOICES, clamp } from './model';

export const CANVAS_W = 1400;
export const CANVAS_H = 480;
export const OVERLAY_W = 900;
export const OVERLAY_H = 420;
export const SCALE_MIN = 0.5;
export const SCALE_MAX = 2;

export interface Box {
  x: number;
  y: number;
  w: number;
  h: number;
}

/** §5.2 section boxes (x, y, w, h). */
export const BOXES = {
  bar: { x: 20, y: 12, w: 1360, h: 40 },
  master: { x: 20, y: 64, w: 150, h: 396 },
  tone: { x: 186, y: 64, w: 150, h: 396 },
  percussion: { x: 352, y: 64, w: 170, h: 396 },
  upper: { x: 538, y: 64, w: 330, h: 396 },
  lower: { x: 884, y: 64, w: 330, h: 396 },
  rotary: { x: 1230, y: 64, w: 150, h: 396 },
} as const satisfies Record<string, Box>;

/**
 * Uniform scale for a viewport (§5.1, §4.4 Zoom). Desktop: fit, clamped to 50–200 % (the native window carries the
 * zoom). Web: a zoom percentage caps the scale; Fit fits the viewport; the scale never drops below 50 % (the page
 * scrolls instead).
 */
export function fitScale(viewportW: number, viewportH: number, build: Build, zoomPercent: number): number {
  const fit = Math.min(viewportW / CANVAS_W, viewportH / CANVAS_H);
  const cap = build === 'web' && zoomPercent > 0 ? zoomPercent / 100 : SCALE_MAX;
  return clamp(Math.min(fit, cap), SCALE_MIN, SCALE_MAX);
}

// ---------------------------------------------------------------------------------------------------------------
// Control geometry. Every control has a key that is unique on the panel and used for data-testid.

export const KNOB_SIZE = 48;
export const BUTTON_SIZE = 30;
export const DRAWBAR_W = 28;
export const DRAWBAR_TRAVEL = 240;
/** Pixels of travel per drawbar position: 240 / 8. */
export const DRAWBAR_STEP = DRAWBAR_TRAVEL / 8;
export const DRAWBAR_CAP_H = 40;
/** y of the drawbar slot (the panel line the shaft comes out of). */
export const DRAWBAR_SLOT_Y = 96;
const DRAWBAR_PITCH = 36;

export type ControlKind = 'knob' | 'drawbar' | 'toggle' | 'radio';

export interface PanelControl {
  /** Unique on the panel; data-testid suffix. */
  key: string;
  kind: ControlKind;
  /** Bound §4.6 parameter. */
  param: string;
  /** For radio buttons: the selector value this button selects. */
  choice?: number;
  /** Text printed on the panel. */
  label: string;
  /** ARIA name: the §2 legend (display name for knobs and drawbars, printed text for buttons). */
  aria: string;
  /** Centre of the control in logical px. For drawbars: centre x, slot y. */
  cx: number;
  cy: number;
  /** Knobs only: BASS and TREBLE carry a centre mark. */
  centreMark?: boolean;
  /** Drawbars only: index into FOOTAGES. */
  footage?: number;
}

export type SectionId = 'master' | 'tone' | 'percussion' | 'upper' | 'lower' | 'rotary';

export interface PanelSection {
  id: SectionId;
  box: Box;
  /** Printed header, if any. */
  header: string | null;
  controls: PanelControl[];
}

function knob(param: string, label: string, aria: string, cx: number, cy: number, centreMark = false): PanelControl {
  return { key: param, kind: 'knob', param, label, aria, cx, cy, centreMark };
}

function toggle(param: string, label: string, cx: number, cy: number): PanelControl {
  return { key: param, kind: 'toggle', param, label, aria: label, cx, cy };
}

function manualControls(prefix: 'u' | 'l', box: Box): PanelControl[] {
  const manual = prefix === 'u' ? 'Upper' : 'Lower';
  const span = (FOOTAGES.length - 1) * DRAWBAR_PITCH + DRAWBAR_W;
  const x0 = box.x + (box.w - span) / 2 + DRAWBAR_W / 2;
  const bars: PanelControl[] = FOOTAGES.map((f, i) => ({
    key: `${prefix}_${f.id}`,
    kind: 'drawbar',
    param: `${prefix}_${f.id}`,
    label: f.display,
    aria: `${manual} ${f.display}`,
    cx: x0 + i * DRAWBAR_PITCH,
    cy: DRAWBAR_SLOT_Y,
    footage: i,
  }));
  const selPitch = 72;
  const s0 = box.x + box.w / 2 - (selPitch * (SELECTOR_CHOICES.length - 1)) / 2;
  const sels: PanelControl[] = SELECTOR_CHOICES.map((c, i) => ({
    key: `${prefix}_sel_${i}`,
    kind: 'radio',
    param: `${prefix}_sel`,
    choice: i,
    label: c,
    aria: c,
    cx: s0 + i * selPitch,
    cy: 405,
  }));
  return [...bars, ...sels];
}

const ROW_1 = 172;
const ROW_2 = 330;

/** The panel sections left to right, each with its controls in §5.2 order (also the Tab order, R-U3). */
export function panelSections(mode: Mode): PanelSection[] {
  const { master, tone, percussion, upper, lower, rotary } = BOXES;
  const mid = (b: Box) => b.x + b.w / 2;
  const col = (b: Box, i: 0 | 1) => b.x + b.w * (i === 0 ? 0.26 : 0.74);
  const dual = mode === 'dual';
  return [
    {
      id: 'master',
      box: master,
      header: null,
      controls: [knob('g_tune', 'TUNE', 'Tune', mid(master), ROW_1), knob('g_volume', 'VOLUME', 'Volume', mid(master), ROW_2)],
    },
    {
      id: 'tone',
      box: tone,
      header: null,
      controls: [
        knob('bass', 'BASS', 'Bass', col(tone, 0), ROW_1, true),
        knob('treble', 'TREBLE', 'Treble', col(tone, 1), ROW_1, true),
        knob('overdrive', 'OVERDRIVE', 'Overdrive', col(tone, 0), ROW_2),
        knob('click', 'KEY CLICK', 'Key click', col(tone, 1), ROW_2),
      ],
    },
    {
      id: 'percussion',
      box: percussion,
      header: 'PERCUSSION',
      controls: [
        toggle('perc_4', '4′', col(percussion, 0), ROW_1 - 12),
        toggle('perc_223', '2⅔′', col(percussion, 1), ROW_1 - 12),
        knob('perc_vol', 'VOLUME', 'Percussion volume', col(percussion, 0), ROW_2),
        knob('perc_decay', 'DECAY', 'Percussion decay', col(percussion, 1), ROW_2),
      ],
    },
    { id: 'upper', box: upper, header: dual ? 'UPPER' : null, controls: manualControls('u', upper) },
    { id: 'lower', box: lower, header: dual ? 'LOWER' : null, controls: dual ? manualControls('l', lower) : [] },
    {
      id: 'rotary',
      box: rotary,
      header: null,
      controls: [
        toggle('rot_on', 'ROTARY ON', col(rotary, 0), ROW_1 - 12),
        toggle('rot_fast', 'SLOW/FAST', col(rotary, 1), ROW_1 - 12),
      ],
    },
  ];
}

/** Registration-bar controls in Tab order (§5.2 row 1). */
export const BAR_CONTROLS = [
  { key: 'prev', aria: '◀' },
  { key: 'next', aria: '▶' },
  { key: 'slot', aria: null },
  { key: 'store', aria: 'STORE' },
  { key: 'manager', aria: 'MANAGER' },
  { key: 'settings', aria: 'SETTINGS' },
] as const;
