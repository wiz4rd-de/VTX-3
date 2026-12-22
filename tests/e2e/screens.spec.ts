// AC-SC1: screenshots of the web build at 50 / 100 / 200 % in both modes, the registration manager, Settings and
// Service, compared with committed baselines (≤ 0.1 % differing pixels, playwright.config.ts). The panel shows the
// first-run state (slot 1 INIT of the default bank). Baselines live in tests/e2e/__screenshots__/<project>-<os>/;
// SPEC §13.4 names Chromium on Linux: chromium-linux/ was generated in Playwright's Ubuntu 24.04 x86_64 image
// (tests/e2e/linux-docker.sh --update-sc1), the OS and Chromium build of CI's ubuntu-24.04 job; chromium-darwin/
// serves local runs on macOS.
import { expect, test, type Page } from '@playwright/test';
import * as h from './helpers';

test.skip(({ browserName }) => browserName !== 'chromium', 'AC-SC1 is a Chromium criterion (SPEC §13.4)');

async function settle(page: Page): Promise<void> {
  await page.mouse.move(1, 1); // off every control: no hover tooltip
  await page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());
  await page.evaluate(() => document.fonts.ready.then(() => undefined));
  await page.waitForTimeout(500);
}

for (const [percent, width, height] of [
  [50, 700, 240],
  [100, 1400, 480],
  [200, 2800, 960],
] as const) {
  for (const mode of ['single', 'dual'] as const) {
    test(`AC-SC1 ${mode} panel at ${percent} %`, async ({ page }) => {
      await page.setViewportSize({ width, height });
      await h.open(page);
      if (mode === 'dual') await h.setMode(page, 'dual');
      await expect(page.getByTestId('canvas')).toHaveAttribute('data-scale', String(percent / 100));
      await settle(page);
      await expect(page).toHaveScreenshot(`${mode}-${percent}.png`);
    });
  }
}

test('AC-SC1 registration manager', async ({ page }) => {
  await page.setViewportSize({ width: 1400, height: 480 });
  await h.open(page);
  await h.openManager(page);
  await settle(page);
  await expect(page).toHaveScreenshot('manager.png');
});

test('AC-SC1 Settings', async ({ page }) => {
  await page.setViewportSize({ width: 1400, height: 480 });
  await h.open(page);
  await h.openSettings(page);
  await settle(page);
  await expect(page).toHaveScreenshot('settings.png');
});

test('AC-SC1 Service', async ({ page }) => {
  await page.setViewportSize({ width: 1400, height: 480 });
  await h.open(page);
  await h.openSettings(page);
  await page.getByTestId('settings-service').click();
  await expect(page.getByTestId('service')).toBeVisible();
  await settle(page);
  await expect(page).toHaveScreenshot('service.png');
});
