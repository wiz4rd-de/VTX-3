// Static description of the panel's parameters (SPEC §4.1, §4.2, §4.6). Values themselves always come from the
// core (R-S3); this module only names and bounds them.

export type Build = 'standalone' | 'plugin' | 'web';
export type Mode = 'single' | 'dual';

/** The nine footages in panel order (§2), with the strings used for caps and display names. */
export interface Footage {
  /** Suffix of the §4.6 parameter IDs (`u_<id>`, `l_<id>`). */
  id: string;
  /** Whole part printed on the cap. */
  whole: string;
  /** Fraction printed on the cap, as [numerator, denominator], or null. */
  frac: [string, string] | null;
  /** The footage as it appears in the §4.6 display names (`5 1/3'`). */
  display: string;
  cap: 'grey' | 'ivory';
}

export const FOOTAGES: readonly Footage[] = [
  { id: '16', whole: '16', frac: null, display: "16'", cap: 'grey' },
  { id: '513', whole: '5', frac: ['1', '3'], display: "5 1/3'", cap: 'grey' },
  { id: '8', whole: '8', frac: null, display: "8'", cap: 'ivory' },
  { id: '4', whole: '4', frac: null, display: "4'", cap: 'ivory' },
  { id: '223', whole: '2', frac: ['2', '3'], display: "2 2/3'", cap: 'grey' },
  { id: '2', whole: '2', frac: null, display: "2'", cap: 'ivory' },
  { id: '135', whole: '1', frac: ['3', '5'], display: "1 3/5'", cap: 'grey' },
  { id: '113', whole: '1', frac: ['1', '3'], display: "1 1/3'", cap: 'grey' },
  { id: '1', whole: '1', frac: null, display: "1'", cap: 'ivory' },
];

export type ParamKind = 'drawbar' | 'selector' | 'toggle' | 'knob';

export interface ParamInfo {
  /** §4.6 parameter ID. */
  id: string;
  /** §4.6 display name; also the legend and ARIA name of knobs and drawbars (§2 "Legend"). */
  name: string;
  kind: ParamKind;
  min: number;
  max: number;
}

function drawbars(prefix: 'u' | 'l', manual: 'Upper' | 'Lower'): ParamInfo[] {
  return FOOTAGES.map((f) => ({
    id: `${prefix}_${f.id}`,
    name: `${manual} ${f.display}`,
    kind: 'drawbar' as const,
    min: 0,
    max: 8,
  }));
}

/** The 32 host parameters in §4.6 order. */
export const PARAMS: readonly ParamInfo[] = [
  ...drawbars('u', 'Upper'),
  { id: 'u_sel', name: 'Upper selector', kind: 'selector', min: 0, max: 3 },
  ...drawbars('l', 'Lower'),
  { id: 'l_sel', name: 'Lower selector', kind: 'selector', min: 0, max: 3 },
  { id: 'perc_4', name: "Percussion 4'", kind: 'toggle', min: 0, max: 1 },
  { id: 'perc_223', name: "Percussion 2 2/3'", kind: 'toggle', min: 0, max: 1 },
  { id: 'perc_vol', name: 'Percussion volume', kind: 'knob', min: 0, max: 127 },
  { id: 'perc_decay', name: 'Percussion decay', kind: 'knob', min: 0, max: 127 },
  { id: 'click', name: 'Key click', kind: 'knob', min: 0, max: 127 },
  { id: 'overdrive', name: 'Overdrive', kind: 'knob', min: 0, max: 127 },
  { id: 'bass', name: 'Bass', kind: 'knob', min: 0, max: 127 },
  { id: 'treble', name: 'Treble', kind: 'knob', min: 0, max: 127 },
  { id: 'rot_on', name: 'Rotary on', kind: 'toggle', min: 0, max: 1 },
  { id: 'rot_fast', name: 'Rotary speed', kind: 'toggle', min: 0, max: 1 },
  { id: 'g_volume', name: 'Volume', kind: 'knob', min: 0, max: 127 },
  { id: 'g_tune', name: 'Tune', kind: 'knob', min: 0, max: 127 },
];

/** Bridge keys of the non-host params the UI shows or changes (settings §4.2/§4.4). */
export const KEY = {
  mode: 'mode',
  rotaryOutput: 'rot_stereo',
  topFilters: 'top_filters',
  keyboardPlay: 'kbd_play',
  zoom: 'zoom',
  upperChannel: 'ch_upper',
  lowerChannel: 'ch_lower',
} as const;

export const SETTING_KEYS: readonly string[] = Object.values(KEY);

const byId = new Map(PARAMS.map((p) => [p.id, p]));

export function paramInfo(id: string): ParamInfo {
  const p = byId.get(id);
  if (!p) throw new Error(`unknown parameter ${id}`);
  return p;
}

export function isParamId(id: string): boolean {
  return byId.has(id);
}

/** Selector choices in order (§4.1 US/LS). */
export const SELECTOR_CHOICES = ['DRAWBAR', 'I', 'II', 'III'] as const;

export const SLOT_COUNT = 64;

/** Zoom values of §4.4: 0 = Fit, otherwise a percentage 50–200 in steps of 10. */
export const ZOOM_VALUES: readonly number[] = [0, ...Array.from({ length: 16 }, (_, i) => 50 + i * 10)];

/** Upper receive channel: 0 = ALL, 1–16. Lower: 1–16 (§4.2). */
export const UPPER_CHANNELS: readonly number[] = Array.from({ length: 17 }, (_, i) => i);
export const LOWER_CHANNELS: readonly number[] = Array.from({ length: 16 }, (_, i) => i + 1);

/** The six service trims of §4.4, in table order. Values travel as integer multiples of their step. */
export interface TrimInfo {
  /** Bridge key. */
  id: string;
  label: string;
  /** Integer step counts. */
  min: number;
  max: number;
  def: number;
}

export const TRIMS: readonly TrimInfo[] = [
  { id: 'trim_slow_low', label: 'Low rotor slow rate', min: 20, max: 200, def: 70 },
  { id: 'trim_slow_high', label: 'High rotor slow rate', min: 20, max: 200, def: 83 },
  { id: 'trim_depth_low', label: 'Low rotor depth', min: 0, max: 200, def: 100 },
  { id: 'trim_depth_high', label: 'High rotor depth', min: 0, max: 200, def: 100 },
  { id: 'trim_am', label: 'High rotor AM depth', min: 0, max: 100, def: 35 },
  { id: 'trim_law', label: 'Drawbar law', min: 20, max: 40, def: 30 },
];

export const TRIM_KEYS: readonly string[] = TRIMS.map((t) => t.id);

/** Every key the store holds a value for. */
export const PARAM_IDS: readonly string[] = [...PARAMS.map((p) => p.id), ...SETTING_KEYS, ...TRIM_KEYS];

export function clamp(v: number, lo: number, hi: number): number {
  return v < lo ? lo : v > hi ? hi : v;
}
