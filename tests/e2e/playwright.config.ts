// Playwright end-to-end suite (SPEC §13: UI criteria run against the web build in Chromium and WebKit). Every test
// name contains its AC ID. The web server is the real web build — `npm run web` with the WASM core from
// web/build.sh — in its test build (`--test`, SPEC §10: Web MIDI double and AnalyserNode tap).
//
//   npm run test:e2e                      dev server (npm run web -- --test)
//   VCX3_E2E_PREVIEW=1 npm run test:e2e   the production bundle ui/dist (npm run preview -- --test)
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { defineConfig, devices } from '@playwright/test';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const preview = process.env.VCX3_E2E_PREVIEW === '1';

// 1400 × 560 CSS px: the 1400 × 480 canvas fits at exactly 100 %, so pointer distances are logical px (§5.1).
const viewport = { width: 1400, height: 560 };

export default defineConfig({
  testDir: '.',
  testMatch: '*.spec.ts',
  outputDir: path.join(root, 'test-results'),
  snapshotPathTemplate: '{testDir}/__screenshots__/{projectName}-{platform}/{arg}{ext}',
  timeout: 90_000,
  expect: {
    timeout: 10_000,
    toHaveScreenshot: { maxDiffPixelRatio: 0.001, animations: 'disabled', caret: 'hide', scale: 'css' },
  },
  fullyParallel: true,
  workers: Number(process.env.VCX3_E2E_WORKERS ?? 4),
  reporter: [['list']],
  use: {
    baseURL: 'http://localhost:5173',
    trace: 'retain-on-failure',
  },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport, deviceScaleFactor: 1 } },
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport, deviceScaleFactor: 1 } },
  ],
  webServer: {
    command: preview ? 'npm run preview -- --test' : 'npm run web -- --test',
    cwd: root,
    url: 'http://localhost:5173/',
    reuseExistingServer: false,
    timeout: 120_000,
    stdout: 'ignore',
    stderr: 'pipe',
  },
});
