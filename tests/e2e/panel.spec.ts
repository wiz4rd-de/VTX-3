// Front panel through the real web build: AC-P1.1 (control map, both modes), AC-P2.1 (EDITED, UI part),
// AC-P3.1 (tooltips per R-P3; expected strings computed here from the SPEC formulas).
import { expect, test, type Page } from '@playwright/test';
import * as h from './helpers';

async function nudge(page: Page, key: string, max: number): Promise<void> {
  const before = await h.valueOf(page, key);
  await h.ctl(page, key).focus();
  // R-U1a: Up +1 (knobs), Down +1 (drawbars); go the other way at the top of the range.
  const isDrawbar = /^[ul]_\d/.test(key);
  const up = before < max;
  await page.keyboard.press(isDrawbar ? (up ? 'ArrowDown' : 'ArrowUp') : up ? 'ArrowUp' : 'ArrowDown');
  await h.expectValue(page, key, up ? before + 1 : before - 1);
}

for (const mode of ['single', 'dual'] as const) {
  test(`AC-P1.1 every control changes its value (${mode})`, async ({ page }) => {
    await h.open(page);
    if (mode === 'dual') await h.setMode(page, 'dual');
    if (mode === 'single') {
      await expect(page.getByTestId('wordmark')).toHaveText('VCX3');
      await expect(page.locator('[data-testid^="ctl-l_"]')).toHaveCount(0);
    } else {
      await expect(page.getByTestId('wordmark')).toHaveCount(0);
      await expect(page.locator('[data-testid^="ctl-l_"]')).toHaveCount(13);
    }
    for (const [key] of h.KNOBS) await nudge(page, key, 127);
    for (const key of [...h.drawbarKeys('u'), ...(mode === 'dual' ? h.drawbarKeys('l') : [])]) await nudge(page, key, 8);
    for (const key of h.TOGGLES) {
      const was = (await h.ctl(page, key).getAttribute('aria-pressed')) === 'true';
      await h.ctl(page, key).click();
      await h.expectPressed(page, key, !was);
    }
    for (const p of mode === 'dual' ? ['u', 'l'] : ['u']) {
      for (const i of [1, 2, 3, 0]) {
        await h.ctl(page, `${p}_sel_${i}`).click();
        await expect(h.ctl(page, `${p}_sel_${i}`)).toHaveAttribute('aria-checked', 'true');
        await expect(page.getByTestId(`led-${p}_sel_${i}`)).toHaveAttribute('data-lit', 'true');
        await expect(page.locator(`[data-testid^="ctl-${p}_sel_"][aria-checked="true"]`)).toHaveCount(1);
      }
    }
  });
}

test('AC-P2.1 EDITED from the panel, a CC and the footswitch; TUNE, VOLUME and a rename stay CLEAN', async ({ page }) => {
  await h.open(page);
  await h.audioRunning(page);
  await expect(h.editedDot(page)).toHaveCount(0);
  await nudge(page, 'g_tune', 127);
  await nudge(page, 'g_volume', 127);
  await expect(h.editedDot(page)).toHaveCount(0);

  await h.openManager(page);
  await page.getByTestId('manager-name-1').dblclick();
  await page.getByTestId('manager-rename').fill('RENAMED');
  await page.keyboard.press('Enter');
  await expect(page.getByTestId('manager-name-1')).toHaveText('RENAMED');
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('1 RENAMED');
  await expect(h.editedDot(page)).toHaveCount(0);

  await nudge(page, 'u_4', 8); // panel edit
  await expect(h.editedDot(page)).toBeVisible();
  await h.selectSlot(page, 1);
  await expect(h.editedDot(page)).toHaveCount(0);

  await h.midiIn(page, [0xb0, 16, 0]); // CC16 = 0: U1 = 0 (R-M1)
  await h.expectValue(page, 'u_16', 0);
  await expect(h.editedDot(page)).toBeVisible();
  await h.selectSlot(page, 1);
  await expect(h.editedDot(page)).toHaveCount(0);

  const fast = await h.ctl(page, 'rot_fast').getAttribute('aria-pressed');
  await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
  await page.keyboard.press('Space'); // computer-keyboard footswitch (R-K1)
  await h.expectPressed(page, 'rot_fast', fast !== 'true');
  await expect(h.editedDot(page)).toBeVisible();
});

test('AC-P3.1 tooltips of every knob at 0, 64, 127 and every drawbar at 0, 4, 8 follow R-P3', async ({ page }) => {
  await h.open(page);
  await h.setMode(page, 'dual');
  const tooltip = page.getByTestId('tooltip');
  const check = async (key: string, legend: string, kind: 'knob' | 'drawbar', values: number[]) => {
    await h.ctl(page, key).hover();
    for (const v of values) {
      await h.setByKeys(page, key, v, kind);
      const want = h.expectedTooltip(key, legend, v);
      await expect(tooltip, `${key} = ${v}`).toHaveText(want);
      await expect(h.ctl(page, key)).toHaveAttribute('aria-valuetext', want);
    }
  };
  for (const [key, legend] of h.KNOBS) await check(key, legend, 'knob', [0, 64, 127]);
  for (const [prefix, manual] of [
    ['u', 'Upper'],
    ['l', 'Lower'],
  ] as const) {
    for (const [id, footage] of h.FOOTAGES) await check(`${prefix}_${id}`, `${manual} ${footage}`, 'drawbar', [0, 4, 8]);
  }
  // R-P3 examples, literally.
  expect(h.expectedTooltip('u_8', "Upper 8'", 4)).toBe("Upper 8' 4 = -12.0 dB");
  expect(h.expectedTooltip('g_volume', 'Volume', 100)).toBe('Volume 7.9 = -2.1 dB');
  expect(h.expectedTooltip('g_tune', 'Tune', 77)).toBe('Tune +10.2 = +10.2 cents');
  expect(h.expectedTooltip('perc_decay', 'Percussion decay', 0)).toBe('Percussion decay 0.0 = 103 ms');
  expect(h.expectedTooltip('perc_decay', 'Percussion decay', 64)).toBe('Percussion decay 5.0 = 1.12 s');
});
