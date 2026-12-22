// Shared helpers for the e2e suite: page set-up through the test build's hooks (SPEC §10), panel access by the UI's
// data-testids, and expectations written from SPEC.md independently of the UI and core code.
import { expect, type Locator, type Page } from '@playwright/test';

// --- Test build hooks (web/test/) -------------------------------------------------------------------------------

export interface MidiDoubleConfig {
  mode?: 'grant' | 'reject' | 'absent';
  inputs?: { id: string; name: string }[];
}

interface TestHooks {
  midi: {
    requests(): number;
    inject(id: string, bytes: number[]): void;
    connect(id: string, name: string): void;
    disconnect(id: string): void;
    listening(id: string): boolean;
  };
  audio: { rmsDb(): number; tapped(): boolean; contextState(): string; sampleRate(): number };
}

declare global {
  interface Window {
    __vtx3Test: TestHooks;
    __vtx3TestConfig?: { midi?: MidiDoubleConfig };
  }
}

export const TEST_INPUT = 'test-input-1';

export interface PageOptions {
  midi?: MidiDoubleConfig;
  /** No IndexedDB at all (F-7). */
  noIndexedDb?: boolean;
  /** Every IndexedDB write throws (F-7 "when a write fails"). */
  failWrites?: boolean;
  /** AudioContext.resume() rejects: the context fails to start (§5.6). */
  failAudioStart?: boolean;
}

/** Installs the per-test configuration; it applies to every load of the page, reloads included. */
export async function prepare(page: Page, o: PageOptions = {}): Promise<void> {
  await page.addInitScript((opts: PageOptions) => {
    window.__vtx3TestConfig = { midi: opts.midi };
    if (opts.noIndexedDb) Object.defineProperty(window, 'indexedDB', { configurable: true, get: () => undefined });
    if (opts.failWrites) {
      IDBObjectStore.prototype.put = function () {
        throw new DOMException('The quota has been exceeded (test)', 'QuotaExceededError');
      };
    }
    if (opts.failAudioStart) {
      AudioContext.prototype.resume = function () {
        return Promise.reject(new DOMException('No audio output device (test)', 'NotAllowedError'));
      };
    }
  }, o);
}

/** Waits for the start card and the core's snapshot (the registration bar renders only after it, R-S3). */
export async function waitForSnapshot(page: Page): Promise<void> {
  await expect(page.getByTestId('start-card')).toBeVisible();
  await expect(page.getByTestId('registration-bar')).toBeVisible();
  await page.evaluate(() => document.fonts.ready.then(() => undefined));
}

export async function load(page: Page, o?: PageOptions): Promise<void> {
  if (o) await prepare(page, o);
  await page.goto('/');
  await waitForSnapshot(page);
}

/** Dismisses the start card (§5.6). */
export async function start(page: Page): Promise<void> {
  await page.getByTestId('start-card').click();
  await expect(page.getByTestId('start-card')).toHaveCount(0);
}

/** Loads the page and dismisses the start card. */
export async function open(page: Page, o?: PageOptions): Promise<void> {
  await load(page, o);
  await start(page);
}

/** Reloads, waits for the snapshot and dismisses the start card. */
export async function reload(page: Page): Promise<void> {
  await page.reload();
  await waitForSnapshot(page);
  await start(page);
}

export async function audioRunning(page: Page): Promise<void> {
  await expect.poll(() => page.evaluate(() => window.__vtx3Test.audio.contextState()), { timeout: 10_000 }).toBe('running');
  await expect.poll(() => page.evaluate(() => window.__vtx3Test.audio.tapped()), { timeout: 10_000 }).toBe(true);
}

export const rmsDb = (page: Page): Promise<number> => page.evaluate(() => window.__vtx3Test.audio.rmsDb());

/** Output level above −60 dBFS (AC-B2's threshold). */
export async function expectSound(page: Page): Promise<void> {
  await expect.poll(() => rmsDb(page), { timeout: 5000, message: 'output RMS > -60 dBFS' }).toBeGreaterThan(-60);
}

/** Output below −100 dBFS (the filter tails have died away). */
export async function expectSilence(page: Page): Promise<void> {
  await expect.poll(() => rmsDb(page), { timeout: 8000, message: 'output RMS < -100 dBFS' }).toBeLessThan(-100);
}

export async function midiIn(page: Page, bytes: number[], id = TEST_INPUT): Promise<void> {
  await page.evaluate(([b, i]) => window.__vtx3Test.midi.inject(i as string, b as number[]), [bytes, id] as const);
}

// --- Panel ---------------------------------------------------------------------------------------------------------

export const ctl = (page: Page, key: string): Locator => page.getByTestId(`ctl-${key}`);
export const slotLabel = (page: Page): Locator => page.getByTestId('slot-label');
export const editedDot = (page: Page): Locator => page.getByTestId('edited-dot');
export const barNotice = (page: Page): Locator => page.getByTestId('bar-notice');

export async function valueOf(page: Page, key: string): Promise<number> {
  return Number(await ctl(page, key).getAttribute('aria-valuenow'));
}

export async function expectValue(page: Page, key: string, v: number): Promise<void> {
  await expect(ctl(page, key)).toHaveAttribute('aria-valuenow', String(v));
}

export async function expectPressed(page: Page, key: string, on: boolean): Promise<void> {
  await expect(ctl(page, key)).toHaveAttribute('aria-pressed', String(on));
}

/** Focuses a knob or drawbar and sets it with R-U1a keys: Home, then Up/Down steps (Shift: 10 for knobs). */
export async function setByKeys(page: Page, key: string, v: number, kind: 'knob' | 'drawbar'): Promise<void> {
  const c = ctl(page, key);
  await c.focus();
  await page.keyboard.press('Home');
  if (kind === 'drawbar') {
    for (let i = 0; i < v; i++) await page.keyboard.press('ArrowDown');
  } else {
    for (let i = 0; i < Math.floor(v / 10); i++) await page.keyboard.press('Shift+ArrowUp');
    for (let i = 0; i < v % 10; i++) await page.keyboard.press('ArrowUp');
  }
  await expectValue(page, key, v);
}

export async function openManager(page: Page): Promise<void> {
  await page.getByTestId('bar-manager').click();
  await expect(page.getByTestId('manager')).toBeVisible();
}

export async function openSettings(page: Page): Promise<void> {
  await page.getByTestId('bar-settings').click();
  await expect(page.getByTestId('settings')).toBeVisible();
}

export async function closeOverlay(page: Page): Promise<void> {
  await page.keyboard.press('Escape');
  await expect(page.locator('[role="dialog"]')).toHaveCount(0);
}

export async function setMode(page: Page, mode: 'single' | 'dual'): Promise<void> {
  await openSettings(page);
  const b = page.getByTestId(`settings-mode-${mode}`);
  await b.click();
  await expect(b).toHaveAttribute('aria-checked', 'true');
  await closeOverlay(page);
}

/** Selects a slot through the manager (Load selected). */
export async function selectSlot(page: Page, slot: number): Promise<void> {
  await openManager(page);
  await page.getByTestId(`manager-num-${slot}`).click();
  await page.getByTestId('manager-load-selected').click();
  await closeOverlay(page);
  await expect(slotLabel(page)).toHaveText(new RegExp(`^${slot}( |$)`));
}

/** Every displayed control value and LED, for before/after comparisons (AC-S3.2). */
export async function panelSnapshot(page: Page): Promise<Record<string, string | null>> {
  return page.evaluate(() => {
    const out: Record<string, string | null> = {};
    for (const el of document.querySelectorAll<HTMLElement>('[data-testid^="ctl-"]')) {
      const id = el.dataset.testid as string;
      out[`${id}:now`] = el.getAttribute('aria-valuenow');
      out[`${id}:text`] = el.getAttribute('aria-valuetext');
      out[`${id}:pressed`] = el.getAttribute('aria-pressed');
      out[`${id}:checked`] = el.getAttribute('aria-checked');
    }
    for (const el of document.querySelectorAll<HTMLElement>('[data-testid^="led-"]')) {
      out[el.dataset.testid as string] = el.dataset.lit ?? null;
    }
    out.slot = document.querySelector('[data-testid="slot-label"]')?.textContent ?? null;
    out.edited = String(document.querySelector('[data-testid="edited-dot"]') !== null);
    out.wordmark = String(document.querySelector('[data-testid="wordmark"]') !== null);
    return out;
  });
}

/** The state blob saved in IndexedDB (R-D3), or null. Call only after the page has opened its database. */
export async function storedState(page: Page): Promise<number[] | null> {
  return page.evaluate(
    () =>
      new Promise<number[] | null>((resolve, reject) => {
        const req = indexedDB.open('vtx3');
        req.onerror = () => reject(req.error);
        req.onsuccess = () => {
          const db = req.result;
          const get = db.transaction('state', 'readonly').objectStore('state').get('current');
          get.onerror = () => reject(get.error);
          get.onsuccess = () => {
            const v = get.result as ArrayBuffer | ArrayBufferView | undefined;
            db.close();
            if (v === undefined) resolve(null);
            else if (v instanceof ArrayBuffer) resolve(Array.from(new Uint8Array(v)));
            else resolve(Array.from(new Uint8Array(v.buffer, v.byteOffset, v.byteLength)));
          };
        };
      }),
  );
}

export async function storedDevices(page: Page): Promise<unknown> {
  return page.evaluate(
    () =>
      new Promise<unknown>((resolve, reject) => {
        const req = indexedDB.open('vtx3');
        req.onerror = () => reject(req.error);
        req.onsuccess = () => {
          const db = req.result;
          const get = db.transaction('state', 'readonly').objectStore('state').get('devices');
          get.onerror = () => reject(get.error);
          get.onsuccess = () => {
            db.close();
            resolve(get.result);
          };
        };
      }),
  );
}

// --- SPEC data, written out independently of the code ----------------------------------------------------------

/** §2 footages in panel order: ID suffix (§4.6) and display name. */
export const FOOTAGES: readonly [string, string][] = [
  ['16', "16'"],
  ['513', "5 1/3'"],
  ['8', "8'"],
  ['4', "4'"],
  ['223', "2 2/3'"],
  ['2', "2'"],
  ['135', "1 3/5'"],
  ['113', "1 1/3'"],
  ['1', "1'"],
];

/** Knobs (§5.2) with their legends (§4.6 display names). */
export const KNOBS: readonly [string, string][] = [
  ['g_tune', 'Tune'],
  ['g_volume', 'Volume'],
  ['bass', 'Bass'],
  ['treble', 'Treble'],
  ['overdrive', 'Overdrive'],
  ['click', 'Key click'],
  ['perc_vol', 'Percussion volume'],
  ['perc_decay', 'Percussion decay'],
];

export const TOGGLES = ['perc_4', 'perc_223', 'rot_on', 'rot_fast'] as const;

export function drawbarKeys(prefix: 'u' | 'l'): string[] {
  return FOOTAGES.map(([id]) => `${prefix}_${id}`);
}

/** R-U3 Tab order: registration bar, then the upper and the lower plate, left to right in §5.2 order (data-testids). */
export function tabOrder(mode: 'single' | 'dual'): string[] {
  const bar = ['bar-prev', 'bar-next', 'bar-slot', 'bar-store', 'bar-manager', 'bar-settings'];
  const manuals = mode === 'dual' ? (['u', 'l'] as const) : (['u'] as const);
  const panel = [
    'g_tune',
    'overdrive',
    'bass',
    'treble',
    'perc_vol',
    'perc_decay',
    ...manuals.flatMap((p) => drawbarKeys(p)),
    'g_volume',
    'click',
    'perc_4',
    'perc_223',
    ...manuals.flatMap((p) => [1, 2, 3, 0].map((i) => `${p}_sel_${i}`)),
    'rot_on',
    'rot_fast',
  ];
  return [...bar, ...panel.map((k) => `ctl-${k}`)];
}

/** §2 round(): halves away from zero. */
export function roundAway(x: number): number {
  return Math.sign(x) * Math.floor(Math.abs(x) + 0.5);
}

/** One decimal; a value that rounds to zero is `0.0` without sign (R-P3). */
function oneDecimal(x: number, signed: boolean): string {
  const r = roundAway(x * 10) / 10;
  if (r === 0) return '0.0';
  return (signed && r > 0 ? '+' : '') + r.toFixed(1);
}

/** R-P3 tooltip of a knob or drawbar, computed from the SPEC formulas (default drawbar law 3.0 dB per step). */
export function expectedTooltip(key: string, legend: string, v: number): string {
  if (/^[ul]_/.test(key)) {
    const engine = v === 0 ? 'off' : `${oneDecimal(-3.0 * (8 - v), true)} dB`;
    return `${legend} ${v} = ${engine}`;
  }
  if (key === 'g_tune') {
    const cents = ((v - 64) * 50) / 64;
    return `${legend} ${oneDecimal(cents, true)} = ${oneDecimal(cents, true)} cents`;
  }
  const shown = oneDecimal(v / 12.7, false);
  let engine: string;
  switch (key) {
    case 'g_volume':
    case 'click':
    case 'perc_vol':
      engine = v === 0 ? '-inf dB' : `${oneDecimal(20 * Math.log10(v / 127), true)} dB`;
      break;
    case 'overdrive':
      engine = `${roundAway(1000 * (1 - v / 127))} kOhm`;
      break;
    case 'bass':
    case 'treble':
      engine = `${oneDecimal(12 * Math.max(-1, Math.min(1, (v - 64) / 63)), true)} dB`;
      break;
    case 'perc_decay': {
      const x = v / 127;
      const a = (10 ** (2 * x) - 1) / 99;
      const tau = 22e-6 * (4.7e3 + 500e3 * a);
      engine = tau < 1 ? `${roundAway(tau * 1000)} ms` : `${(roundAway(tau * 100) / 100).toFixed(2)} s`;
      break;
    }
    default:
      throw new Error(`no R-P3 rule for ${key}`);
  }
  return `${legend} ${shown} = ${engine}`;
}

// --- §4.5 files ------------------------------------------------------------------------------------------------

/** A registration as the §4.1 fields, in §4.5 key order. */
export interface Reg {
  name: string;
  upper: number[];
  upper_sel: number;
  lower: number[];
  lower_sel: number;
  perc_4: number;
  perc_223: number;
  perc_vol: number;
  perc_decay: number;
  click: number;
  overdrive: number;
  bass: number;
  treble: number;
  rotary_on: number;
  rotary_fast: number;
}

export const INIT_REG: Reg = {
  name: 'INIT',
  upper: [8, 8, 8, 0, 0, 0, 0, 0, 0],
  upper_sel: 0,
  lower: [0, 0, 8, 8, 0, 0, 0, 0, 0],
  lower_sel: 0,
  perc_4: 0,
  perc_223: 0,
  perc_vol: 100,
  perc_decay: 40,
  click: 40,
  overdrive: 0,
  bass: 64,
  treble: 64,
  rotary_on: 0,
  rotary_fast: 0,
};

function regLines(r: Reg, withVersion: boolean): string[] {
  const esc = (s: string) => s.replace(/\\/g, '\\\\').replace(/"/g, '\\"');
  const arr = (a: number[]) => `[${a.join(', ')}]`;
  return [
    '{',
    ...(withVersion ? ['  "vtx3": 1,'] : []),
    `  "name": "${esc(r.name)}",`,
    `  "upper": ${arr(r.upper)},`,
    `  "upper_sel": ${r.upper_sel},`,
    `  "lower": ${arr(r.lower)},`,
    `  "lower_sel": ${r.lower_sel},`,
    `  "perc_4": ${r.perc_4},`,
    `  "perc_223": ${r.perc_223},`,
    `  "perc_vol": ${r.perc_vol},`,
    `  "perc_decay": ${r.perc_decay},`,
    `  "click": ${r.click},`,
    `  "overdrive": ${r.overdrive},`,
    `  "bass": ${r.bass},`,
    `  "treble": ${r.treble},`,
    `  "rotary_on": ${r.rotary_on},`,
    `  "rotary_fast": ${r.rotary_fast}`,
    '}',
  ];
}

/** §4.5 canonical `.vtx3` text. */
export function canonicalRegistration(r: Reg): string {
  return `${regLines(r, true).join('\n')}\n`;
}

/** §4.5 canonical `.vtx3bank` text. */
export function canonicalBank(regs: Reg[]): string {
  const body = regs.map((r) => regLines(r, false).map((l) => `    ${l}`).join('\n')).join(',\n');
  return `{\n  "vtx3": 1,\n  "registrations": [\n${body}\n  ]\n}\n`;
}

export async function readDownload(download: import('@playwright/test').Download): Promise<string> {
  const stream = await download.createReadStream();
  const chunks: Buffer[] = [];
  for await (const c of stream) chunks.push(c as Buffer);
  return Buffer.concat(chunks).toString('utf8');
}
