// Pointer, wheel, typed entry and keyboard on the real web build: AC-U1.1 (R-U1, R-U1a) and AC-U2.1 (R-U2).
// The viewport fits the canvas at 100 %, so CSS px equal logical px.
import { expect, test, type Page } from '@playwright/test';
import * as h from './helpers';

const FINE = process.platform === 'darwin' ? 'Meta' : 'Control'; // R-U1 "Ctrl/Cmd"

async function centre(page: Page, key: string): Promise<{ x: number; y: number }> {
  const b = (await h.ctl(page, key).boundingBox())!;
  return { x: b.x + b.width / 2, y: b.y + Math.min(b.height / 2, 24) };
}

async function drag(page: Page, key: string, dy: number, modifier?: string): Promise<void> {
  const c = await centre(page, key);
  await page.mouse.move(c.x, c.y);
  if (modifier) await page.keyboard.down(modifier);
  await page.mouse.down();
  await page.mouse.move(c.x, c.y + dy / 2, { steps: 3 });
  await page.mouse.move(c.x, c.y + dy, { steps: 3 });
  await page.mouse.up();
  if (modifier) await page.keyboard.up(modifier);
}

async function typeInto(page: Page, key: string, text: string): Promise<void> {
  await h.ctl(page, key).dblclick();
  const entry = page.getByTestId(`entry-${key}`);
  await expect(entry).toBeFocused();
  await entry.fill(text);
  await page.keyboard.press('Enter');
  await expect(entry).toHaveCount(0);
}

test('AC-U1.1 knobs: drag, fine drag, wheel, Shift+wheel, typed entry', async ({ page }) => {
  await h.open(page);
  await h.setByKeys(page, 'bass', 64, 'knob');
  await drag(page, 'bass', -20);
  await h.expectValue(page, 'bass', 74); // 20 px up: +10 (1 unit per 2 px)
  await drag(page, 'bass', -20, FINE);
  await h.expectValue(page, 'bass', 76); // fine: 1 unit per 8 px → +2
  const c = await centre(page, 'bass');
  await page.mouse.move(c.x, c.y);
  await page.mouse.wheel(0, -100); // one notch up
  await h.expectValue(page, 'bass', 77);
  await page.keyboard.down('Shift');
  await page.mouse.wheel(0, -100);
  await page.keyboard.up('Shift');
  await h.expectValue(page, 'bass', 87); // Shift: ±10
  await typeInto(page, 'click', '12');
  await h.expectValue(page, 'click', 127); // 12 on the 0–10 scale clamps to 127
  await typeInto(page, 'click', 'abc');
  await h.expectValue(page, 'click', 127); // a non-number reverts
});

test('AC-U1.1 TUNE typed 10 cents gives 77 (+10.2 cents)', async ({ page }) => {
  await h.open(page);
  await typeInto(page, 'g_tune', '10');
  await h.expectValue(page, 'g_tune', 77);
  await expect(h.ctl(page, 'g_tune')).toHaveAttribute('aria-valuetext', 'Tune +10.2 = +10.2 cents');
});

test('AC-U1.1 drawbars: drag 60 px down, typed 5 and 9, Down and End on a focused drawbar', async ({ page }) => {
  await h.open(page);
  await h.setByKeys(page, 'u_4', 0, 'drawbar');
  await drag(page, 'u_4', 60);
  await h.expectValue(page, 'u_4', 2); // one position per 30 px
  await typeInto(page, 'u_4', '5');
  await h.expectValue(page, 'u_4', 5);
  await typeInto(page, 'u_4', '9');
  await h.expectValue(page, 'u_4', 8);
  await h.setByKeys(page, 'u_2', 3, 'drawbar');
  await page.keyboard.press('ArrowDown');
  await h.expectValue(page, 'u_2', 4);
  await page.keyboard.press('End');
  await h.expectValue(page, 'u_2', 8);
});

test('AC-U2.1 every shortcut acts and no note sounds', async ({ page }) => {
  await h.open(page);
  await h.audioRunning(page);
  await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
  const silent = async () => expect(await h.rmsDb(page)).toBeLessThan(-100);

  await page.keyboard.press('Alt+KeyB');
  await expect(page.getByTestId('manager')).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(page.getByTestId('manager')).toHaveCount(0);

  await page.keyboard.press('Alt+Comma');
  await expect(page.getByTestId('settings')).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(page.getByTestId('settings')).toHaveCount(0);

  await h.setByKeys(page, 'u_513', 3, 'drawbar');
  await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
  await expect(h.editedDot(page)).toBeVisible();
  await page.keyboard.down('Alt');
  await page.keyboard.down('KeyS'); // S also plays D4 without Alt
  await page.waitForTimeout(300);
  await silent();
  await page.keyboard.up('KeyS');
  await page.keyboard.up('Alt');
  await expect(h.barNotice(page)).toHaveText('Stored to 1');
  await expect(h.editedDot(page)).toHaveCount(0);

  await page.keyboard.press('Alt+ArrowRight');
  await expect(h.slotLabel(page)).toHaveText('2 JAZZ');
  await page.keyboard.press('Alt+ArrowLeft');
  await expect(h.slotLabel(page)).toHaveText('1 INIT');
  await page.waitForTimeout(300);
  await silent();
});
