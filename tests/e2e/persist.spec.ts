// Web persistence: AC-F7.1 (web part), AC-S3.2, the F-7 save schedule and R-D3 storage.
import { expect, test } from '@playwright/test';
import * as h from './helpers';

const NOT_SAVED = 'Changes will not be saved in this browser.';

test('AC-F7.1 web: a drawbar edit and a STORE return after a reload within 1 s', async ({ page }) => {
  await h.open(page);
  await h.selectSlot(page, 3);
  const old = await h.valueOf(page, 'u_4');
  const edited = old === 5 ? 6 : 5;
  await h.setByKeys(page, 'u_4', edited, 'drawbar');
  await page.getByTestId('bar-store').click();
  await expect(h.barNotice(page)).toHaveText('Stored to 3');
  await expect(h.editedDot(page)).toHaveCount(0);
  const before = await h.panelSnapshot(page);
  await h.reload(page); // well inside the 1 s save delay: the final save on pagehide keeps it
  expect(await h.panelSnapshot(page)).toEqual(before);
  // The stored slot holds the edit.
  await h.selectSlot(page, 4);
  await h.selectSlot(page, 3);
  await h.expectValue(page, 'u_4', edited);
});

test('AC-F7.1 web: an edit survives closing the tab within 1 s', async ({ page, context }) => {
  await h.open(page);
  const old = await h.valueOf(page, 'g_volume');
  const v = old === 90 ? 80 : 90;
  await h.setByKeys(page, 'g_volume', v, 'knob');
  await page.close({ runBeforeUnload: true });
  const next = await context.newPage();
  await h.open(next);
  await h.expectValue(next, 'g_volume', v);
});

test('AC-F7.1 web: without IndexedDB the status message shows and VCX3 runs in memory', async ({ page }) => {
  await h.open(page, { noIndexedDb: true });
  await expect(h.barNotice(page)).toHaveText(NOT_SAVED);
  await h.setByKeys(page, 'u_16', 3, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await h.openSettings(page);
  await expect(page.getByTestId('settings-status')).toHaveText(''); // the Settings line is for "Could not save state"
  await h.closeOverlay(page);
  await h.reload(page);
  await expect(h.barNotice(page)).toHaveText(NOT_SAVED);
  await h.expectValue(page, 'u_16', 8); // nothing was saved: the first-run state (slot 1 INIT) again
});

test('AC-F7.1 web: a failing IndexedDB write raises the notice once, then the status message', async ({ page }) => {
  await h.open(page, { failWrites: true });
  await h.setByKeys(page, 'g_volume', 77, 'knob');
  await expect(h.barNotice(page)).toHaveText(/^Could not save state: .+/, { timeout: 4000 });
  await expect(h.barNotice(page)).toHaveText(NOT_SAVED, { timeout: 8000 });
  await h.setByKeys(page, 'g_volume', 70, 'knob');
  await page.waitForTimeout(1600);
  await expect(h.barNotice(page)).toHaveText(NOT_SAVED); // the notice is not repeated while saving keeps failing
});

test('AC-S3.2 after a reload every displayed value and LED equals the state before', async ({ page }) => {
  await h.open(page);
  await h.setMode(page, 'dual');
  await h.setByKeys(page, 'u_16', 3, 'drawbar');
  await h.setByKeys(page, 'u_1', 6, 'drawbar');
  await h.setByKeys(page, 'l_2', 7, 'drawbar');
  await h.setByKeys(page, 'bass', 100, 'knob');
  await h.setByKeys(page, 'perc_decay', 12, 'knob');
  await h.setByKeys(page, 'g_tune', 70, 'knob');
  await h.setByKeys(page, 'g_volume', 91, 'knob');
  await h.ctl(page, 'u_sel_2').click();
  await h.ctl(page, 'l_sel_3').click();
  await expect(h.ctl(page, 'l_sel_3')).toHaveAttribute('aria-checked', 'true');
  for (const t of ['perc_4', 'rot_on', 'rot_fast']) {
    const was = await h.ctl(page, t).getAttribute('aria-pressed');
    await h.ctl(page, t).click();
    await h.expectPressed(page, t, was !== 'true');
  }
  await expect(page.getByTestId('led-u_sel_2')).toHaveAttribute('data-lit', 'true');
  const before = await h.panelSnapshot(page);
  await h.reload(page);
  await expect(page.getByTestId('led-u_sel_2')).toHaveAttribute('data-lit', 'true');
  expect(await h.panelSnapshot(page)).toEqual(before);
});

test('F-7 web: saved 1 s after the last change, at least every 5 s while changes continue', async ({ page }) => {
  await h.open(page);
  await h.setByKeys(page, 'g_volume', 90, 'knob');
  await expect.poll(() => h.storedState(page), { timeout: 4000 }).not.toBeNull();
  await page.waitForTimeout(1200);
  const s0 = await h.storedState(page);
  expect(s0, 'a state blob is stored').not.toBeNull();
  const vol = h.ctl(page, 'g_volume');
  await vol.focus();
  await page.keyboard.press((await h.valueOf(page, 'g_volume')) > 64 ? 'ArrowDown' : 'ArrowUp');
  await page.waitForTimeout(500);
  expect(await h.storedState(page), 'not saved before 1 s').toEqual(s0);
  await expect.poll(() => h.storedState(page), { timeout: 2500 }).not.toEqual(s0);

  // Continuous changes every 400 ms: a save still happens within 5 s of the first change.
  await page.waitForTimeout(1200);
  const s1 = await h.storedState(page);
  const t0 = Date.now();
  let savedAfter: number | null = null;
  for (let i = 0; i < 16 && savedAfter === null; i++) {
    await page.keyboard.press(i % 2 === 0 ? 'ArrowUp' : 'ArrowDown');
    await page.waitForTimeout(400);
    if (JSON.stringify(await h.storedState(page)) !== JSON.stringify(s1)) savedAfter = Date.now() - t0;
  }
  expect(savedAfter, 'saved during continuous changes').not.toBeNull();
  expect(savedAfter!).toBeLessThan(5800);
});

test('F-7 web: a final save when the page is hidden', async ({ page }) => {
  await h.open(page);
  await h.setByKeys(page, 'g_volume', 90, 'knob');
  await expect.poll(() => h.storedState(page), { timeout: 4000 }).not.toBeNull();
  await page.waitForTimeout(1200);
  const s0 = await h.storedState(page);
  await h.setByKeys(page, 'u_513', 2, 'drawbar');
  await page.evaluate(() => {
    Object.defineProperty(document, 'visibilityState', { configurable: true, get: () => 'hidden' });
    document.dispatchEvent(new Event('visibilitychange'));
  });
  await expect.poll(() => h.storedState(page), { timeout: 600 }).not.toEqual(s0);
});

test('R-D3 web: the state lives in IndexedDB vcx3 / state / current as a §4.7 blob', async ({ page }) => {
  await h.open(page);
  await h.setByKeys(page, 'u_2', 4, 'drawbar');
  await expect.poll(() => h.storedState(page), { timeout: 4000 }).not.toBeNull();
  const blob = (await h.storedState(page))!;
  expect(String.fromCharCode(...blob.slice(0, 4))).toBe('VCX3');
  expect(blob[4] | (blob[5] << 8)).toBe(1);
});
