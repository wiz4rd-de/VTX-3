#!/usr/bin/env node
// Dev aid: renders the harness (real UI sources + test-only fake core) in Chromium and writes PNG screenshots of
// the panel and overlays to the directory given as the first argument (never into the repository).
//   node ui/test/screenshots.mjs <out-dir>

import { mkdirSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createServer } from 'vite';
import { chromium } from '@playwright/test';

const out = process.argv[2];
if (!out) {
  console.error('usage: node ui/test/screenshots.mjs <out-dir>');
  process.exit(2);
}
const repoUi = fileURLToPath(new URL('..', import.meta.url));
if (resolve(out).startsWith(resolve(repoUi, '..'))) {
  console.error('refusing to write screenshots inside the repository');
  process.exit(2);
}
mkdirSync(out, { recursive: true });

const server = await createServer({ configFile: fileURLToPath(new URL('./harness/vite.config.ts', import.meta.url)) });
await server.listen();
const base = `http://localhost:${server.config.server.port}/`;
const browser = await chromium.launch();

/**
 * @param {string} name
 * @param {string} query
 * @param {{ w?: number, h?: number, act?: (page: import('@playwright/test').Page) => Promise<void> }} [o]
 */
async function shot(name, query, o = {}) {
  const page = await browser.newPage({ viewport: { width: o.w ?? 1400, height: o.h ?? 480 } });
  page.on('pageerror', (e) => console.error(`[${name}] page error:`, e.message));
  page.on('console', (m) => {
    if (m.type() === 'error' || m.type() === 'warning') console.error(`[${name}] console ${m.type()}:`, m.text());
  });
  await page.goto(base + query);
  await page.waitForSelector('[data-testid="registration-bar"]');
  await page.evaluate(() => document.fonts.ready);
  if (o.act) await o.act(page);
  await page.waitForTimeout(150);
  await page.screenshot({ path: join(out, `${name}.png`) });
  await page.close();
  console.log(`wrote ${name}.png`);
}

const demo = '?demo=1';
const SINGLE = { w: 852, h: 480 };
await shot('single-100', demo, SINGLE);
await shot('dual-100', `${demo}&mode=dual`);
await shot('single-edited-notice', `${demo}&edited=1&notice=Stored%20to%203`, SINGLE);
await shot('dual-50', `${demo}&mode=dual`, { w: 700, h: 240 });
await shot('dual-200', `${demo}&mode=dual`, { w: 2800, h: 960 });
await shot('letterbox', demo, { w: 1400, h: 800 });
await shot('tooltip', demo, {
  act: async (p) => {
    await p.hover('[data-testid="ctl-u_8"]');
    await p.waitForSelector('[data-testid="tooltip"]');
  },
});
await shot('manager', demo, { act: (p) => p.click('[data-testid="bar-manager"]') });
await shot('manager-rename', demo, {
  act: async (p) => {
    await p.click('[data-testid="bar-manager"]');
    await p.dblclick('[data-testid="manager-name-5"]');
    await p.keyboard.type('X');
  },
});
await shot('settings-standalone', `${demo}&mode=dual&status=save_failed`, {
  act: (p) => p.click('[data-testid="bar-settings"]'),
});
await shot('settings-plugin', `${demo}&build=plugin`, { act: (p) => p.click('[data-testid="bar-settings"]') });
await shot('settings-web', `${demo}&build=web`, {
  act: async (p) => {
    await p.click('[data-testid="start-card"]');
    await p.click('[data-testid="bar-settings"]');
  },
});
await shot('settings-web-denied', `${demo}&build=web&midi=denied`, {
  act: async (p) => {
    await p.click('[data-testid="start-card"]');
    await p.click('[data-testid="bar-settings"]');
  },
});
await shot('service', demo, {
  act: async (p) => {
    await p.click('[data-testid="bar-settings"]');
    await p.click('[data-testid="settings-service"]');
  },
});
await shot('web-start', `${demo}&build=web`);
await shot('focus-ring', demo, {
  act: async (p) => {
    for (let i = 0; i < 8; i++) await p.keyboard.press('Tab');
  },
});

await browser.close();
await server.close();
