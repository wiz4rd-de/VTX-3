// The web page itself: serving (AC-B2, §15.2), the §5.6 page and fallback states (AC-SC2, AC-F1.1 web part),
// and the production bundle (AC-SC3).
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { expect, test, type Page } from '@playwright/test';
import { checkDist } from '../../web/check-dist.mjs';
import * as h from './helpers';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');

const ISOLATION_TEXT =
  'VTX-3 needs to be opened from http://localhost:5173 (cross-origin isolation is off). Start it with npm run web.';
const MIDI_UNAVAILABLE = 'MIDI not available — use the computer keyboard.';

test('AC-B2 npm run web serves http://localhost:5173 with COOP/COEP; key A sounds after the start card', async ({
  page,
  request,
}) => {
  const res = await page.goto('/');
  expect(res, 'the page loads').not.toBeNull();
  expect(res!.url()).toBe('http://localhost:5173/');
  expect(res!.headers()['cross-origin-opener-policy']).toBe('same-origin');
  expect(res!.headers()['cross-origin-embedder-policy']).toBe('require-corp');
  for (const f of ['vtx3-web.js', 'vtx3-web-engine.js', 'vtx3-core.js', 'vtx3-core.wasm']) {
    const r = await request.get(`/${f}`);
    expect(r.ok(), f).toBe(true);
    expect(r.headers()['cross-origin-embedder-policy'], f).toBe('require-corp');
    expect(r.headers()['cross-origin-opener-policy'], f).toBe('same-origin');
  }
  await expect(page).toHaveTitle('VTX-3');
  expect(await page.evaluate(() => crossOriginIsolated)).toBe(true);
  await h.waitForSnapshot(page);
  await h.start(page);
  await h.audioRunning(page);
  expect(await h.rmsDb(page)).toBeLessThan(-100);
  await page.keyboard.down('KeyA');
  await h.expectSound(page);
  await page.keyboard.up('KeyA');
  await h.expectSilence(page);
});

test('AC-SC2 before the first gesture the start card shows over the panel', async ({ page }) => {
  await h.load(page);
  await expect(page.getByTestId('start-card')).toHaveText('Click or press any key to start VTX-3');
  await expect(page.getByTestId('registration-bar')).toBeVisible();
  expect(await page.evaluate(() => window.__vtx3Test.audio.contextState())).not.toBe('running');
  expect(await page.evaluate(() => window.__vtx3Test.midi.requests())).toBe(0);
});

test('AC-SC2 the context stays suspended before the gesture when the browser starts it while the page loads', async ({
  page,
}) => {
  // WebKit lets a new AudioContext run by itself a moment after construction; on a slow machine (WebKit on Linux)
  // that happens while the page still opens IndexedDB. Here every context starts itself 50 ms after construction
  // and IndexedDB answers 500 ms late, so the start always falls into the page's start-up.
  await page.addInitScript(() => {
    const Native = AudioContext;
    window.AudioContext = class extends Native {
      constructor(options?: AudioContextOptions) {
        super(options);
        setTimeout(() => void this.resume().catch(() => undefined), 50);
      }
    };
    const open = IDBFactory.prototype.open;
    IDBFactory.prototype.open = function (...args: Parameters<IDBFactory['open']>) {
      const req = open.apply(this, args);
      let onsuccess: ((this: IDBRequest, ev: Event) => unknown) | null = null;
      Object.defineProperty(req, 'onsuccess', { configurable: true, get: () => onsuccess, set: (f) => (onsuccess = f) });
      req.addEventListener('success', (ev) => setTimeout(() => onsuccess?.call(req, ev), 500));
      return req;
    };
  });
  await h.load(page);
  await page.waitForTimeout(600);
  const states = [];
  for (let i = 0; i < 5; i++) {
    states.push(await page.evaluate(() => window.__vtx3Test.audio.contextState()));
    await page.waitForTimeout(100);
  }
  expect(states, 'no audio before the gesture (§5.6)').not.toContain('running');
  await h.start(page);
  await h.audioRunning(page);
});

test('AC-SC2 served without COOP/COEP the page shows the isolation message', async ({ page }) => {
  await page.route('**/*', async (route) => {
    const response = await route.fetch();
    const headers = { ...response.headers() };
    delete headers['cross-origin-opener-policy'];
    delete headers['cross-origin-embedder-policy'];
    await route.fulfill({ response, headers });
  });
  await page.goto('/');
  await expect(page.getByTestId('problem')).toHaveText(ISOLATION_TEXT);
  expect(await page.evaluate(() => crossOriginIsolated)).toBe(false);
  await expect(page.getByTestId('registration-bar')).toHaveCount(0);
  await expect(page.getByTestId('start-card')).toHaveCount(0);
});

test('AC-SC2 requestMIDIAccess rejected: Settings shows the MIDI fallback text', async ({ page }) => {
  await h.open(page, { midi: { mode: 'reject' } });
  await expect.poll(() => page.evaluate(() => window.__vtx3Test.midi.requests())).toBe(1);
  await h.openSettings(page);
  await expect(page.getByTestId('settings-midi-unavailable')).toHaveText(MIDI_UNAVAILABLE);
  await expect(page.getByTestId('settings-midi-inputs')).toHaveCount(0);
});

test('AC-SC2 without Web MIDI (Safari): Settings shows the MIDI fallback text', async ({ page }) => {
  await h.open(page, { midi: { mode: 'absent' } });
  await h.openSettings(page);
  await expect(page.getByTestId('settings-midi-unavailable')).toHaveText(MIDI_UNAVAILABLE);
});

test('AC-SC3 ui/dist has no raster images and no test-build code', () => {
  expect(checkDist(path.join(root, 'ui', 'dist'))).toEqual([]);
});

test('§5.6 no AudioWorklet: the UI is replaced by the message naming the problem', async ({ page }) => {
  await page.addInitScript(() => {
    Object.defineProperty(window, 'AudioWorkletNode', { configurable: true, value: undefined });
  });
  await page.goto('/');
  await expect(page.getByTestId('problem')).toHaveText(
    'VTX-3 needs a browser with AudioWorklet support. Open it in current Chrome or Edge, or in Safari 17 or later.',
  );
});

test('§5.6 WASM fails to load: the UI is replaced by the message naming web/build.sh', async ({ page }) => {
  await page.route('**/vtx3-core.wasm', (route) => route.fulfill({ status: 404, body: 'missing' }));
  await page.goto('/');
  await expect(page.getByTestId('problem')).toHaveText(
    'VTX-3 could not load its audio engine (WebAssembly). Run web/build.sh, then start the page again with npm run web.',
  );
});

test('§5.6 the context fails to start: "No audio output available." and the panel stays usable', async ({ page }) => {
  await h.open(page, { failAudioStart: true });
  await expect(h.barNotice(page)).toHaveText('No audio output available.');
  const v = await h.valueOf(page, 'u_4');
  await h.setByKeys(page, 'u_4', v === 6 ? 2 : 6, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await h.openManager(page);
  await h.closeOverlay(page);
});

async function ledsLit(page: Page): Promise<string[]> {
  return page.locator('[data-testid^="led-"][data-lit="true"]').evaluateAll((els) => els.map((e) => (e as HTMLElement).dataset.testid ?? ''));
}

test('AC-F1.1 web: the saved slot 5 shows behind the start card with dark LEDs; the dismissing click activates nothing', async ({
  page,
}) => {
  await h.open(page);
  await h.selectSlot(page, 5);
  await expect(h.slotLabel(page)).toHaveText('5 BALLAD');
  await page.reload();
  await h.waitForSnapshot(page);
  await expect(h.slotLabel(page)).toHaveText('5 BALLAD');
  await expect(h.editedDot(page)).toHaveCount(0);
  expect(await ledsLit(page), 'every LED is dark before the gesture').toEqual([]);
  const before = await h.panelSnapshot(page);
  // The dismissing click lands where ROTARY ON is; it reaches no control.
  const box = (await h.ctl(page, 'rot_on').boundingBox())!;
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  await expect(page.getByTestId('start-card')).toHaveCount(0);
  await page.waitForTimeout(300);
  const after = await h.panelSnapshot(page);
  for (const k of Object.keys(before).filter((k) => !k.startsWith('led-'))) expect(after[k], k).toBe(before[k]);
  await expect(h.barNotice(page)).toHaveText('');
  // Then the panel lights: each selector's selected button has its LED on.
  for (const p of ['u']) {
    const sel = await page.locator(`[data-testid^="ctl-${p}_sel_"][aria-checked="true"]`).getAttribute('data-testid');
    await expect(page.getByTestId(sel!.replace('ctl-', 'led-'))).toHaveAttribute('data-lit', 'true');
  }
  await expect.poll(() => page.evaluate(() => window.__vtx3Test.midi.requests())).toBe(1);
});

test('AC-F1.1 web: the key that dismisses the start card plays nothing and changes nothing', async ({ page }) => {
  await h.load(page);
  const before = await h.panelSnapshot(page);
  await page.keyboard.press('Space'); // the footswitch key: swallowed by the card
  await expect(page.getByTestId('start-card')).toHaveCount(0);
  await h.audioRunning(page);
  await page.waitForTimeout(300);
  const after = await h.panelSnapshot(page);
  for (const k of Object.keys(before).filter((k) => !k.startsWith('led-'))) expect(after[k], k).toBe(before[k]);
  expect(await h.rmsDb(page)).toBeLessThan(-100);
});

test('AC-F1.1 web: a key-down that dismisses the card does not play its note', async ({ page }) => {
  await h.load(page);
  await page.keyboard.down('KeyA');
  await expect(page.getByTestId('start-card')).toHaveCount(0);
  await h.audioRunning(page);
  await page.waitForTimeout(400);
  expect(await h.rmsDb(page)).toBeLessThan(-100);
  await page.keyboard.up('KeyA');
});

test('AC-F1.1 web: files dropped before the gesture are ignored', async ({ page }) => {
  await h.load(page);
  const file = h.canonicalRegistration({ ...h.INIT_REG, name: 'DROPPED', upper: [1, 2, 3, 4, 5, 6, 7, 8, 1] });
  const before = await h.panelSnapshot(page);
  const dt = await page.evaluateHandle((text) => {
    const d = new DataTransfer();
    d.items.add(new File([text], 'dropped.vtx3', { type: 'application/octet-stream' }));
    return d;
  }, file);
  await page.dispatchEvent('[data-testid="viewport"]', 'dragover', { dataTransfer: dt });
  await page.dispatchEvent('[data-testid="viewport"]', 'drop', { dataTransfer: dt });
  await page.waitForTimeout(300);
  await h.start(page);
  await page.waitForTimeout(300);
  await expect(page.getByTestId('manager')).toHaveCount(0);
  const after = await h.panelSnapshot(page);
  for (const k of Object.keys(before).filter((k) => !k.startsWith('led-'))) expect(after[k], k).toBe(before[k]);
});
