// AC-U3.1 on the real web build: Tab order in both modes (R-U3, expected order written from §5.2), a visible 2 px
// `--legend` focus ring, focus kept inside overlays, axe-core (pinned devDependency) and the contrast script.
import { execFileSync } from 'node:child_process';
import { createRequire } from 'node:module';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { expect, test, type Page } from '@playwright/test';
import * as h from './helpers';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const require = createRequire(import.meta.url);
const LEGEND_RGB = 'rgb(236, 233, 225)'; // --legend #ECE9E1 (§11)

async function focused(page: Page): Promise<{ id: string | null; ring: string }> {
  return page.evaluate(() => {
    const el = document.activeElement as HTMLElement | null;
    if (!el) return { id: null, ring: '' };
    const s = getComputedStyle(el);
    return { id: el.dataset.testid ?? el.tagName, ring: `${s.outlineStyle} ${s.outlineWidth} ${s.outlineColor}` };
  });
}

for (const mode of ['single', 'dual'] as const) {
  test(`AC-U3.1 Tab reaches every control once in R-U3 order with a visible ring (${mode})`, async ({ page }) => {
    await h.open(page);
    if (mode === 'dual') await h.setMode(page, 'dual');
    const order = h.tabOrder(mode);
    // From the first control: focus it with Shift+Tab from the second so that :focus-visible applies.
    await page.getByTestId(order[1]).focus();
    await page.keyboard.press('Shift+Tab');
    const seen: string[] = [];
    for (let i = 0; i < order.length; i++) {
      if (i > 0) await page.keyboard.press('Tab');
      const f = await focused(page);
      seen.push(f.id ?? '');
      expect(f.ring, `focus ring on ${f.id}`).toBe(`solid 2px ${LEGEND_RGB}`);
    }
    expect(seen).toEqual(order);
    expect(new Set(seen).size).toBe(seen.length);
  });
}

test('AC-U3.1 focus stays inside an open overlay (Settings, manager)', async ({ page }) => {
  await h.open(page);
  for (const [button, overlay] of [
    ['bar-settings', 'settings'],
    ['bar-manager', 'manager'],
  ] as const) {
    await page.getByTestId(button).click();
    await expect(page.getByTestId(overlay)).toBeVisible();
    for (let i = 0; i < 40; i++) {
      await page.keyboard.press(i % 7 === 6 ? 'Shift+Tab' : 'Tab');
      const inside = await page.evaluate(
        (id) => document.querySelector(`[data-testid="${id}"]`)?.contains(document.activeElement) ?? false,
        overlay,
      );
      expect(inside, `focus inside ${overlay} after ${i + 1} presses`).toBe(true);
    }
    await h.closeOverlay(page);
  }
});

async function axe(page: Page): Promise<{ id: string; nodes: string[] }[]> {
  await page.addScriptTag({ path: require.resolve('axe-core/axe.min.js') });
  return page.evaluate(async () => {
    const w = window as unknown as {
      axe: { run(ctx: Document, opts: object): Promise<{ violations: { id: string; nodes: { target: string[] }[] }[] }> };
    };
    // Panel legends and drawbar numbers are exempt from contrast as a hardware replica (R-U3); the R-U3 pairs
    // are checked by the contrast script below.
    const r = await w.axe.run(document, { rules: { 'color-contrast': { enabled: false } } });
    return r.violations.map((v) => ({ id: v.id, nodes: v.nodes.map((n) => n.target.join(' ')) }));
  });
}

test('AC-U3.1 axe-core: no violations (missing names included) on the panel in both modes and on every overlay', async ({
  page,
}) => {
  await h.open(page);
  expect(await axe(page), 'Single panel').toEqual([]);
  await h.setMode(page, 'dual');
  expect(await axe(page), 'Dual panel').toEqual([]);
  await h.openManager(page);
  expect(await axe(page), 'manager').toEqual([]);
  await h.closeOverlay(page);
  await h.openSettings(page);
  expect(await axe(page), 'Settings').toEqual([]);
  await page.getByTestId('settings-service').click();
  await expect(page.getByTestId('service')).toBeVisible();
  expect(await axe(page), 'Service').toEqual([]);
});

test('AC-U3.1 every control has its legend as ARIA name', async ({ page }) => {
  await h.open(page);
  await h.setMode(page, 'dual');
  for (const [key, legend] of h.KNOBS) await expect(h.ctl(page, key)).toHaveAccessibleName(legend);
  for (const [p, manual] of [
    ['u', 'Upper'],
    ['l', 'Lower'],
  ] as const) {
    for (const [id, footage] of h.FOOTAGES) await expect(h.ctl(page, `${p}_${id}`)).toHaveAccessibleName(`${manual} ${footage}`);
  }
});

test('AC-U3.1 contrast script: overlay and tooltip text reach 4.5:1 (theme.css)', () => {
  const out = execFileSync(process.execPath, [path.join(root, 'ui', 'scripts', 'contrast.mjs')], { encoding: 'utf8' });
  expect(out).not.toMatch(/fail/i);
});
