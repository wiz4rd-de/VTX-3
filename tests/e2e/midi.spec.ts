// Web MIDI through the §10 double: AC-S3.3 (update rate), the §5.5 web device section, F-3 by program change and
// R-M1 (an input that disappears releases the MIDI-held keys). Safari has no Web MIDI (§9.2); in WebKit these
// tests exercise the page's code through the double, which stands in for the API.
import { expect, test } from '@playwright/test';
import * as h from './helpers';

test('AC-S3.3 mocked MIDI CC18 = 127 shows the upper 8′ drawbar at 8 within 100 ms', async ({ page }) => {
  await h.open(page);
  await h.audioRunning(page);
  await h.midiIn(page, [0xb0, 18, 0]);
  await h.expectValue(page, 'u_8', 0);
  const ms = await page.evaluate(
    () =>
      new Promise<number>((resolve, reject) => {
        const el = document.querySelector('[data-testid="ctl-u_8"]') as HTMLElement;
        const t0 = performance.now();
        const obs = new MutationObserver(() => {
          if (el.getAttribute('aria-valuenow') === '8') {
            obs.disconnect();
            resolve(performance.now() - t0);
          }
        });
        obs.observe(el, { attributes: true, attributeFilter: ['aria-valuenow'] });
        window.__vtx3Test.midi.inject('test-input-1', [0xb0, 18, 127]);
        setTimeout(() => reject(new Error('the drawbar did not reach 8 within 1 s')), 1000);
      }),
  );
  expect(ms).toBeLessThan(100);
  await expect(h.ctl(page, 'u_8')).toHaveAttribute('aria-valuetext', "Upper 8' 8 = 0.0 dB");
});

test('§5.5 web MIDI inputs: enabled when first seen, unchecking persists, unplugged inputs disappear', async ({ page }) => {
  const long = 'An extremely long MIDI keyboard device name, port 1';
  await h.open(page, {
    midi: {
      inputs: [
        { id: 'in-a', name: 'Keys A' },
        { id: 'in-b', name: long },
      ],
    },
  });
  await h.audioRunning(page);
  await h.openSettings(page);
  const a = page.getByTestId('settings-midi-input-in-a');
  const b = page.getByTestId('settings-midi-input-in-b');
  await expect(a).toBeChecked();
  await expect(b).toBeChecked();
  await expect(b).toHaveAttribute('aria-label', long);
  await expect(page.getByTestId('settings-midi-inputs')).toContainText('…');

  await a.click();
  await expect(a).not.toBeChecked();
  await expect.poll(() => h.storedDevices(page)).toEqual(['in-a']);
  await h.closeOverlay(page);
  // An unchecked input is not merged; an enabled one is.
  await h.midiIn(page, [0x90, 60, 100], 'in-a');
  await page.waitForTimeout(400);
  expect(await h.rmsDb(page)).toBeLessThan(-100);
  await h.midiIn(page, [0x90, 60, 100], 'in-b');
  await h.expectSound(page);

  // Unplugging in-b removes it from the list and releases its held note (R-M1).
  await page.evaluate(() => window.__vtx3Test.midi.disconnect('in-b'));
  await h.expectSilence(page);
  await h.openSettings(page);
  await expect(b).toHaveCount(0);
  // A new input is enabled.
  await page.evaluate(() => window.__vtx3Test.midi.connect('in-c', 'Pads C'));
  await expect(page.getByTestId('settings-midi-input-in-c')).toBeChecked();
  await h.closeOverlay(page);

  // The unchecked ID is remembered (IndexedDB `devices`).
  await h.reload(page);
  await h.openSettings(page);
  await expect(page.getByTestId('settings-midi-input-in-a')).not.toBeChecked();
  await expect(page.getByTestId('settings-midi-input-in-b')).toBeChecked();
});

test('R-M1 web: an unplugged MIDI input releases the MIDI-held keys; computer-keyboard keys stay', async ({ page }) => {
  await h.open(page);
  await h.audioRunning(page);
  await page.keyboard.down('KeyA'); // C4 from the computer keyboard
  await h.midiIn(page, [0x90, 72, 100]); // C5 from MIDI, never released by a note-off
  await h.expectSound(page);
  await page.evaluate(() => window.__vtx3Test.midi.disconnect('test-input-1'));
  await page.waitForTimeout(300);
  await h.expectSound(page); // the computer-keyboard key still sounds
  await page.keyboard.up('KeyA');
  await h.expectSilence(page); // nothing holds C5 any more
});

test('R-M1 web: notes from MIDI channels play with sample offsets and release cleanly', async ({ page }) => {
  await h.open(page);
  await h.audioRunning(page);
  // Running status (R-M2): one status byte, two notes.
  await h.midiIn(page, [0x90, 60, 100, 64, 100]);
  await h.expectSound(page);
  await h.midiIn(page, [0x80, 60, 0]);
  await h.midiIn(page, [0x90, 64, 0]);
  await h.expectSilence(page);
});

test('F-3 web: a MIDI program change selects slot pc + 1, reloads the current slot, ignores 64–127 (both modes)', async ({
  page,
}) => {
  await h.open(page);
  await h.audioRunning(page);
  await h.midiIn(page, [0xc0, 2]); // program change 2 on channel 1 (upper receive channel ALL)
  await expect(h.slotLabel(page)).toHaveText('3 GOSPEL');
  await expect(h.editedDot(page)).toHaveCount(0);
  const u1 = await h.valueOf(page, 'u_1');
  await h.setByKeys(page, 'u_1', u1 === 8 ? 7 : 8, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await h.midiIn(page, [0xc0, 2]); // the current slot by program change reloads it, discarding the edit (F-3)
  await expect(h.editedDot(page)).toHaveCount(0);
  await h.expectValue(page, 'u_1', u1);
  await h.midiIn(page, [0xc0, 64]); // 64–127 are ignored (R-M1)
  await h.midiIn(page, [0xc0, 127]);
  await page.waitForTimeout(300);
  await expect(h.slotLabel(page)).toHaveText('3 GOSPEL');
  await h.midiIn(page, [0xc0, 63]);
  await expect(h.slotLabel(page)).toHaveText('64 INIT');

  await h.setMode(page, 'dual');
  await h.midiIn(page, [0xc1, 3]); // on the lower receive channel 2 (§4.2 default): handled as below in R-M1
  await expect(h.slotLabel(page)).toHaveText('4 ROCK');
  await h.midiIn(page, [0xc0, 0]);
  await expect(h.slotLabel(page)).toHaveText('1 INIT');
});
