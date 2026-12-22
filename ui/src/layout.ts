// The fixed logical-px layout of SPEC §5.1/§5.2 — 852 × 480 in Single, 1400 × 480 in Dual — and the scale-to-fit rule.

import type { Build, Mode } from './model';
import { FOOTAGES, SELECTOR_CHOICES, clamp } from './model';

export const CANVAS_W_DUAL = 1400;
export const CANVAS_H = 480;
export const OVERLAY_H = 420;
export const SCALE_MIN = 0.5;
export const SCALE_MAX = 2;

export interface Box {
  x: number;
  y: number;
  w: number;
  h: number;
}

/** Wood around the panel: end cheeks, the lid with its front lip above, the rail below. */
export const CHEEK_W = 40;
export const LID_H = 66;
export const PANEL_BOTTOM = 466;
/** y of the step between the upper plate (small knobs, drawbars) and the lower plate (large knobs, switches). */
export const STEP_Y = 326;
/** Offset of the Lower manual's columns from the Upper's: the width the second drawbar set adds. */
const MANUAL_DX = 548;

/** Canvas width: Single is narrower by the second drawbar set. */
export function canvasW(mode: Mode): number {
  return mode === 'dual' ? CANVAS_W_DUAL : CANVAS_W_DUAL - MANUAL_DX;
}

/** Overlays are 900 px wide, or as wide as the Single canvas allows. */
export function overlayW(mode: Mode): number {
  return Math.min(900, canvasW(mode) - 32);
}

/** §5.2 section boxes (x, y, w, h). The rotary section stands right of the last selector, so it moves with the mode. */
export const BOXES = {
  barSingle: { x: 52, y: 10, w: 748, h: 40 },
  barDual: { x: 52, y: 10, w: 1296, h: 40 },
  tone: { x: 48, y: 66, w: 218, h: 256 },
  upper: { x: 272, y: 66, w: 476, h: 256 },
  lower: { x: 272 + MANUAL_DX, y: 66, w: 476, h: 256 },
  master: { x: 48, y: 330, w: 218, h: 130 },
  percussion: { x: 290, y: 330, w: 110, h: 130 },
  upperSelector: { x: 424, y: 330, w: 228, h: 130 },
  lowerSelector: { x: 424 + MANUAL_DX, y: 330, w: 228, h: 130 },
  rotarySingle: { x: 660, y: 330, w: 114, h: 130 },
  rotaryDual: { x: 660 + MANUAL_DX, y: 330, w: 114, h: 130 },
} as const satisfies Record<string, Box>;

/** Right edge of the panel plates, where the right cheek begins. */
export function panelRight(mode: Mode): number {
  return canvasW(mode) - CHEEK_W;
}

/**
 * Uniform scale for a viewport (§5.1, §4.4 Zoom). Desktop: fit, clamped to 50–200 % (the native window carries the
 * zoom and the mode's width). Web: a zoom percentage caps the scale; Fit fits the viewport; the scale never drops
 * below 50 % (the page scrolls instead). On the web Single is fitted as if it were as wide as Dual, so that the
 * controls keep their size and the panel gets narrower; only below 100 % does it use the width it saves.
 */
export function fitScale(viewportW: number, viewportH: number, build: Build, zoomPercent: number, mode: Mode): number {
  const fitWidth = (w: number) => Math.min(viewportW / w, viewportH / CANVAS_H);
  const own = fitWidth(canvasW(mode));
  const fit = build === 'web' ? Math.max(fitWidth(CANVAS_W_DUAL), Math.min(own, 1)) : own;
  const cap = build === 'web' && zoomPercent > 0 ? zoomPercent / 100 : SCALE_MAX;
  return clamp(Math.min(fit, cap), SCALE_MIN, SCALE_MAX);
}

// ---------------------------------------------------------------------------------------------------------------
// Control geometry. Every control has a key that is unique on the panel and used for data-testid.

/** Small knobs (upper plate) and large knobs (VOLUME, KEY CLICK). */
export const KNOB_SMALL = 44;
export const KNOB_LARGE = 62;
export const BUTTON_W = 38;
export const BUTTON_H = 64;
export const DRAWBAR_W = 45;
export const DRAWBAR_TRAVEL = 160;
/** Pixels of travel per drawbar position: 160 / 8 (the same distance as in R-U1). */
export const DRAWBAR_STEP = DRAWBAR_TRAVEL / 8;
export const DRAWBAR_CAP_H = 68;
/** y of the drawbar opening: the lower edge of the lid. */
export const DRAWBAR_SLOT_Y = LID_H;
/** Shaft that stays visible above the cap at position 0. */
export const DRAWBAR_REST = 6;
export const DRAWBAR_PITCH = 52;

export type ControlKind = 'knob' | 'drawbar' | 'toggle' | 'radio';

export interface PanelControl {
  /** Unique on the panel; data-testid suffix. */
  key: string;
  kind: ControlKind;
  /** Bound §4.6 parameter. */
  param: string;
  /** For radio buttons: the selector value this button selects. */
  choice?: number;
  /** Text printed on the panel; null when the group legend stands for it. */
  label: string | null;
  /** ARIA name: the §2 legend. */
  aria: string;
  /** Centre of the control in logical px. For drawbars: centre x, slot y. */
  cx: number;
  cy: number;
  /** Knobs only: diameter in logical px. */
  size?: number;
  /** Buttons only: cap colour. */
  cap?: 'grey' | 'ivory';
  /** Drawbars only: index into FOOTAGES. */
  footage?: number;
}

export type SectionId = 'tone' | 'upper' | 'lower' | 'master' | 'percussion' | 'upperSelector' | 'lowerSelector' | 'rotary';

/** A legend printed for several controls; `bracket` draws a line from the first to the last of them. */
export interface GroupLegend {
  text: string;
  cx: number;
  /** Top of the text line. */
  y: number;
  bracket?: { x1: number; x2: number };
}

export interface PanelSection {
  id: SectionId;
  box: Box;
  legends: GroupLegend[];
  controls: PanelControl[];
}

const KNOB_COLS = [108, 206] as const;
const KNOB_ROWS = [108, 190, 272] as const;
/** Centre line of the lower plate's large knobs and switches, and the top of its group legends. */
const LOWER_CY = 375;
const GROUP_Y = 434;
const MANUAL_LEGEND_Y = 305;
/** Centre of the first drawbar (16′) of the Upper manual. */
const BAR_X0 = 302;
const BUTTON_PITCH = 54;

function knob(param: string, label: string, aria: string, cx: number, cy: number, size: number): PanelControl {
  return { key: param, kind: 'knob', param, label, aria, cx, cy, size };
}

function toggle(param: string, label: string, aria: string, cx: number): PanelControl {
  return { key: param, kind: 'toggle', param, label, aria, cx, cy: LOWER_CY, cap: 'ivory' };
}

function drawbars(prefix: 'u' | 'l', dx: number): PanelControl[] {
  const manual = prefix === 'u' ? 'Upper' : 'Lower';
  return FOOTAGES.map((f, i) => ({
    key: `${prefix}_${f.id}`,
    kind: 'drawbar',
    param: `${prefix}_${f.id}`,
    label: f.display,
    aria: `${manual} ${f.display}`,
    cx: BAR_X0 + dx + i * DRAWBAR_PITCH,
    cy: DRAWBAR_SLOT_Y,
    footage: i,
  }));
}

/** The selector in panel order I, II, III, DRAWBARS; `choice` is the value of the button. */
function selector(id: 'upperSelector' | 'lowerSelector', prefix: 'u' | 'l', dx: number): PanelSection {
  const x0 = 452 + dx;
  const x = (i: number) => x0 + i * BUTTON_PITCH;
  return {
    id,
    box: BOXES[id],
    legends: [
      { text: 'PRESET', cx: x(1), y: GROUP_Y, bracket: { x1: x(0), x2: x(2) } },
      { text: 'DRAWBARS', cx: x(3), y: GROUP_Y },
    ],
    controls: [1, 2, 3, 0].map((choice, i) => ({
      key: `${prefix}_sel_${choice}`,
      kind: 'radio',
      param: `${prefix}_sel`,
      choice,
      label: choice === 0 ? null : SELECTOR_CHOICES[choice],
      aria: SELECTOR_CHOICES[choice],
      cx: x(i),
      cy: LOWER_CY,
      cap: 'grey',
    })),
  };
}

function manual(id: 'upper' | 'lower', dx: number, legend: string | null): PanelSection {
  const x1 = BAR_X0 + dx;
  const x2 = x1 + (FOOTAGES.length - 1) * DRAWBAR_PITCH;
  return {
    id,
    box: BOXES[id],
    legends: legend === null ? [] : [{ text: legend, cx: (x1 + x2) / 2, y: MANUAL_LEGEND_Y, bracket: { x1, x2 } }],
    controls: drawbars(id === 'upper' ? 'u' : 'l', dx),
  };
}

/** The panel sections, upper plate then lower plate, each left to right in §5.2 order (also the Tab order, R-U3). */
export function panelSections(mode: Mode): PanelSection[] {
  const dual = mode === 'dual';
  const [k0, k1] = KNOB_COLS;
  const [r0, r1, r2] = KNOB_ROWS;
  const rx = 690 + (dual ? MANUAL_DX : 0);
  return [
    {
      id: 'tone',
      box: BOXES.tone,
      legends: [],
      controls: [
        knob('g_tune', 'TUNE', 'Tune', k0, r0, KNOB_SMALL),
        knob('overdrive', 'OVERDRIVE', 'Overdrive', k1, r0, KNOB_SMALL),
        knob('bass', 'BASS', 'Bass', k0, r1, KNOB_SMALL),
        knob('treble', 'TREBLE', 'Treble', k1, r1, KNOB_SMALL),
        knob('perc_vol', 'PERCUS VOL', 'Percussion volume', k0, r2, KNOB_SMALL),
        knob('perc_decay', 'PERCUS DECAY', 'Percussion decay', k1, r2, KNOB_SMALL),
      ],
    },
    manual('upper', 0, dual ? 'UPPER' : null),
    ...(dual ? [manual('lower', MANUAL_DX, 'LOWER')] : []),
    {
      id: 'master',
      box: BOXES.master,
      legends: [],
      controls: [
        knob('g_volume', 'VOLUME', 'Volume', k0, LOWER_CY, KNOB_LARGE),
        knob('click', 'KEY CLICK', 'Key click', k1, LOWER_CY, KNOB_LARGE),
      ],
    },
    {
      id: 'percussion',
      box: BOXES.percussion,
      legends: [{ text: 'PERCUSSION', cx: 345, y: GROUP_Y }],
      controls: [toggle('perc_4', '4′', '4′', 318), toggle('perc_223', '2⅔′', '2⅔′', 318 + BUTTON_PITCH)],
    },
    selector('upperSelector', 'u', 0),
    ...(dual ? [selector('lowerSelector', 'l', MANUAL_DX)] : []),
    {
      id: 'rotary',
      box: dual ? BOXES.rotaryDual : BOXES.rotarySingle,
      legends: [{ text: 'ROTARY EFFECT', cx: rx + BUTTON_PITCH / 2, y: GROUP_Y }],
      controls: [toggle('rot_on', 'ON', 'ROTARY ON', rx), toggle('rot_fast', 'FAST', 'SLOW/FAST', rx + BUTTON_PITCH)],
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
