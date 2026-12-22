// The §6 flows through the front panel, the registration manager, Settings and Service of the web build:
// AC-F3.1, AC-F4.1, AC-F5.1, AC-F6.1, AC-F8.1. Default bank names per §15.3.
import { expect, test, type Page } from '@playwright/test';
import * as h from './helpers';

const blur = (page: Page) => page.evaluate(() => (document.activeElement as HTMLElement | null)?.blur());

test('AC-F3.1 ▶ from an EDITED slot 3 loads slot 4 CLEAN while a chord keeps sounding; ◀ on slot 1 gives 64', async ({
  page,
}) => {
  await h.open(page);
  await h.audioRunning(page);
  await h.selectSlot(page, 3);
  await expect(h.slotLabel(page)).toHaveText('3 GOSPEL');
  if ((await h.ctl(page, 'perc_4').getAttribute('aria-pressed')) !== 'true') await h.ctl(page, 'perc_4').click();
  await h.expectPressed(page, 'perc_4', true);
  await h.setByKeys(page, 'u_1', (await h.valueOf(page, 'u_1')) === 3 ? 4 : 3, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await blur(page);
  for (const k of ['KeyA', 'KeyD', 'KeyG']) await page.keyboard.down(k);
  await h.expectSound(page);
  await page.getByTestId('bar-next').click();
  await expect(h.slotLabel(page)).toHaveText('4 ROCK');
  await expect(h.editedDot(page)).toHaveCount(0);
  await page.waitForTimeout(200);
  await h.expectSound(page); // held keys keep sounding with the new registration (F-3)
  for (const k of ['KeyA', 'KeyD', 'KeyG']) await page.keyboard.up(k);
  await h.selectSlot(page, 1);
  await page.getByTestId('bar-prev').click();
  await expect(h.slotLabel(page)).toHaveText('64 INIT');
  await page.getByTestId('bar-next').click();
  await expect(h.slotLabel(page)).toHaveText('1 INIT');
});

test('AC-F4.1 STORE writes EDITED slot 3 with its name; Store here on row 9 writes slot 9 and makes it current', async ({
  page,
}) => {
  await h.open(page);
  await h.selectSlot(page, 3);
  const v16 = (await h.valueOf(page, 'u_16')) === 2 ? 5 : 2;
  await h.setByKeys(page, 'u_16', v16, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await page.getByTestId('bar-store').click();
  await expect(h.barNotice(page)).toHaveText('Stored to 3');
  await expect(h.editedDot(page)).toHaveCount(0);
  await expect(h.slotLabel(page)).toHaveText('3 GOSPEL');
  await h.selectSlot(page, 4);
  await h.selectSlot(page, 3);
  await h.expectValue(page, 'u_16', v16);

  const v1 = (await h.valueOf(page, 'u_1')) === 7 ? 1 : 7;
  await h.setByKeys(page, 'u_1', v1, 'drawbar');
  await expect(h.editedDot(page)).toBeVisible();
  await h.openManager(page);
  await page.getByTestId('manager-num-9').click();
  await page.getByTestId('manager-store-here').click();
  await expect(page.getByTestId('manager-notice')).toHaveText('Stored to 9');
  await expect(page.getByTestId('manager-name-9')).toHaveText('GOSPEL');
  await expect(page.getByTestId('manager-row-9')).toHaveAttribute('aria-current', 'true');
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('9 GOSPEL');
  await expect(h.editedDot(page)).toHaveCount(0);
  await h.selectSlot(page, 4);
  await h.selectSlot(page, 9);
  await h.expectValue(page, 'u_1', v1);
  await h.expectValue(page, 'u_16', v16);
});

/** Registration manager → Load file…, answering the browser's file picker. */
async function loadFile(page: Page, files: { name: string; text: string }[]): Promise<void> {
  const chooser = page.waitForEvent('filechooser');
  await page.getByTestId('manager-load-file').click();
  await (await chooser).setFiles(files.map((f) => ({ name: f.name, mimeType: 'application/octet-stream', buffer: Buffer.from(f.text) })));
}

/**
 * A web export is a download whose file name VTX-3 proposes as the `download` attribute of the link it clicks
 * (ui/src/bridge.ts); this records every proposed name. The browser may still adjust the name it suggests:
 * WebKit on Linux replaces spaces with `_`. So the §4.5 export name is checked on the proposed name, and the
 * browser's suggestion against that.
 */
async function recordExportNames(page: Page): Promise<void> {
  await page.addInitScript(() => {
    const w = window as unknown as { __vtx3Exports: string[] };
    w.__vtx3Exports = [];
    const click = HTMLAnchorElement.prototype.click;
    HTMLAnchorElement.prototype.click = function (this: HTMLAnchorElement) {
      if (this.download) w.__vtx3Exports.push(this.download);
      return click.call(this);
    };
  });
}

async function exportFile(page: Page, button: 'bank' | 'registration'): Promise<{ name: string; text: string }> {
  const download = page.waitForEvent('download');
  await page.getByTestId(`manager-export-${button}`).click();
  const d = await download;
  const names = await page.evaluate(() => (window as unknown as { __vtx3Exports: string[] }).__vtx3Exports);
  const name = names[names.length - 1] ?? '';
  const webkitLinux = page.context().browser()?.browserType().name() === 'webkit' && process.platform === 'linux';
  expect(d.suggestedFilename(), "the browser's suggested file name").toBe(webkitLinux ? name.split(' ').join('_') : name);
  return { name, text: await h.readDownload(d) };
}

async function dropFiles(page: Page, files: { name: string; text: string }[]): Promise<void> {
  const dt = await page.evaluateHandle((fs) => {
    const d = new DataTransfer();
    for (const f of fs) d.items.add(new File([f.text], f.name, { type: 'application/octet-stream' }));
    return d;
  }, files);
  await page.dispatchEvent('[data-testid="viewport"]', 'dragover', { dataTransfer: dt });
  await page.dispatchEvent('[data-testid="viewport"]', 'drop', { dataTransfer: dt });
}

test('AC-F5.1 registration manager: files, rename, row drag, exports, a .wav, two dropped files, Cancel', async ({
  page,
}) => {
  await recordExportNames(page);
  await h.open(page);
  await h.selectSlot(page, 2);
  await expect(h.slotLabel(page)).toHaveText('2 JAZZ');
  await h.openManager(page);

  // .vtx3 → panel state with its name, EDITED, current slot unchanged.
  const reg: h.Reg = {
    ...h.INIT_REG,
    name: 'E2E "REG" 1',
    upper: [1, 2, 3, 4, 5, 6, 7, 8, 0],
    upper_sel: 2,
    lower: [8, 7, 6, 5, 4, 3, 2, 1, 0],
    perc_4: 1,
    perc_vol: 120,
    click: 0,
    bass: 70,
    rotary_on: 1,
  };
  const regText = h.canonicalRegistration(reg);
  await loadFile(page, [{ name: 'e2e-reg.vtx3', text: regText }]);
  await expect(page.getByTestId('manager-notice')).toHaveText('Loaded e2e-reg.vtx3');
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('2 E2E "REG" 1');
  await expect(h.editedDot(page)).toBeVisible();
  for (const [i, [id]] of h.FOOTAGES.entries()) await h.expectValue(page, `u_${id}`, reg.upper[i]);
  await expect(h.ctl(page, 'u_sel_2')).toHaveAttribute('aria-checked', 'true');
  await h.expectValue(page, 'perc_vol', 120);
  await h.expectValue(page, 'bass', 70);
  await h.expectPressed(page, 'rot_on', true);

  // Export registration: the §4.5 export name; import then export is byte-identical.
  await h.openManager(page);
  const exReg = await exportFile(page, 'registration');
  expect(exReg.name).toBe('E2E _REG_ 1.vtx3');
  expect(exReg.text).toBe(regText);

  // .vtx3bank → all 64 slots and names; panel state, current slot and EDITED unchanged.
  const bank: h.Reg[] = Array.from({ length: 64 }, (_, i) => ({
    ...h.INIT_REG,
    name: `B${String(i + 1).padStart(2, '0')}`,
    upper: [i % 9, 8, 0, 0, 0, 0, 0, 0, (i * 5) % 9],
    perc_decay: i,
  }));
  const bankText = h.canonicalBank(bank);
  await loadFile(page, [{ name: 'e2e.vtx3bank', text: bankText }]);
  await expect(page.getByTestId('manager-notice')).toHaveText('Bank loaded from e2e.vtx3bank');
  await expect(page.getByTestId('manager-name-1')).toHaveText('B01');
  await expect(page.getByTestId('manager-name-64')).toHaveText('B64');
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('2 E2E "REG" 1');
  await expect(h.editedDot(page)).toBeVisible();
  await h.openManager(page);
  const exBank = await exportFile(page, 'bank');
  expect(exBank.name).toBe('VTX-3 bank.vtx3bank');
  expect(exBank.text).toBe(bankText);

  // Rename: normalised by the core (§4.3).
  await page.getByTestId('manager-name-5').dblclick();
  await page.getByTestId('manager-rename').fill('é😀abcdefghijklm');
  await page.keyboard.press('Enter');
  await expect(page.getByTestId('manager-name-5')).toHaveText('??abcdefghij');

  // Row drag 2 → 9: registration and name copied, target selected, panel and current slot unchanged.
  const from = (await page.getByTestId('manager-num-2').boundingBox())!;
  const to = (await page.getByTestId('manager-num-9').boundingBox())!;
  await page.mouse.move(from.x + from.width / 2, from.y + from.height / 2);
  await page.mouse.down();
  await page.mouse.move(from.x + from.width / 2, from.y + from.height / 2 + 6, { steps: 2 });
  await page.mouse.move(to.x + to.width / 2, to.y + to.height / 2, { steps: 8 });
  await page.mouse.up();
  await expect(page.getByTestId('manager-name-9')).toHaveText('B02');
  await expect(page.getByTestId('manager-row-9')).toHaveAttribute('aria-selected', 'true');
  await expect(page.getByTestId('manager-row-2')).toHaveAttribute('aria-current', 'true');
  await page.getByTestId('manager-load-selected').click();
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('9 B02');
  await h.expectValue(page, 'u_16', 1);
  await h.expectValue(page, 'perc_decay', 1);

  // A .wav is not a VTX-3 file.
  await h.openManager(page);
  await loadFile(page, [{ name: 'organ.wav', text: 'RIFF....WAVEfmt ' }]);
  await expect(page.getByTestId('manager-notice')).toHaveText('Not a VTX-3 file: organ.wav');
  // §5.4: a file name longer than 40 characters is shortened in the middle with `…`.
  const longName = 'a-registration-file-name-longer-than-forty-characters.wav';
  await loadFile(page, [{ name: longName, text: 'RIFF' }]);
  await expect(page.getByTestId('manager-notice')).toHaveText(/^Not a VTX-3 file: .*…/);
  const shown = ((await page.getByTestId('manager-notice').textContent()) ?? '').slice('Not a VTX-3 file: '.length);
  const [head, tail, ...rest] = shown.split('…');
  expect(rest, shown).toEqual([]);
  expect(shown.length, shown).toBeLessThanOrEqual(40);
  expect(longName.startsWith(head) && longName.endsWith(tail), shown).toBe(true);
  expect(Math.abs(head.length - tail.length), `${shown}: cut in the middle`).toBeLessThanOrEqual(1);

  // Two files dropped: only the first is used, and the manager opens to show the result.
  await h.closeOverlay(page);
  const a = h.canonicalRegistration({ ...h.INIT_REG, name: 'FIRST' });
  const b = h.canonicalRegistration({ ...h.INIT_REG, name: 'SECOND' });
  await dropFiles(page, [
    { name: 'first.vtx3', text: a },
    { name: 'second.vtx3', text: b },
  ]);
  await expect(page.getByTestId('manager')).toBeVisible();
  await expect(page.getByTestId('manager-notice')).toHaveText('Loaded first.vtx3');
  await h.closeOverlay(page);
  await expect(h.slotLabel(page)).toHaveText('9 FIRST');

  // Cancel in the file dialog changes nothing.
  const before = await h.panelSnapshot(page);
  await h.openManager(page);
  const names = await page.locator('[data-testid^="manager-name-"]').allTextContents();
  const chooser = page.waitForEvent('filechooser');
  await page.getByTestId('manager-load-file').click();
  await (await chooser).setFiles([]);
  await page.waitForTimeout(300);
  await expect(page.getByTestId('manager-notice')).toHaveText('');
  expect(await page.locator('[data-testid^="manager-name-"]').allTextContents()).toEqual(names);
  await h.closeOverlay(page);
  expect(await h.panelSnapshot(page)).toEqual(before);
});

test('AC-F6.1 Dual → Single → Dual releases the lower keys, keeps upper keys sounding and lower fields', async ({
  page,
}) => {
  await h.open(page);
  await h.audioRunning(page);
  await h.setMode(page, 'dual');
  await expect(page.getByTestId('section-lower')).toContainText('LOWER');
  await h.setByKeys(page, 'l_16', 5, 'drawbar');
  await h.ctl(page, 'l_sel_1').click();
  await expect(h.ctl(page, 'l_sel_1')).toHaveAttribute('aria-checked', 'true');
  const lower = async () =>
    Object.fromEntries(Object.entries(await h.panelSnapshot(page)).filter(([k]) => k.startsWith('ctl-l_')));
  const lowerBefore = await lower();

  await blur(page);
  await page.keyboard.down('KeyA'); // upper manual (computer keyboard)
  await h.midiIn(page, [0x91, 48, 100]); // lower manual: lower receive channel 2 (§4.2 default)
  await h.expectSound(page);

  await h.setMode(page, 'single');
  await expect(page.getByTestId('section-lower')).toHaveCount(0);
  await expect(page.locator('[data-testid^="ctl-l_"]')).toHaveCount(0);
  await h.expectSound(page); // the upper key keeps sounding

  await h.setMode(page, 'dual');
  await expect(page.getByTestId('section-lower')).toContainText('LOWER');
  expect(await lower()).toEqual(lowerBefore);

  await page.keyboard.up('KeyA');
  await h.expectSilence(page); // the lower key was released at Dual → Single
});

test('AC-F8.1 Service: high rotor slow rate 1.50, 9, abc; Reset; CLEAN; values survive a restart', async ({ page }) => {
  await h.open(page);
  await expect(h.editedDot(page)).toHaveCount(0);
  await h.openSettings(page);
  await page.getByTestId('settings-service').click();
  await expect(page.getByTestId('service')).toBeVisible();
  const field = page.getByTestId('trim-input-trim_slow_high');
  const reset = page.getByTestId('trim-reset-trim_slow_high');
  await expect(field).toHaveValue('0.83 Hz');

  const type = async (text: string) => {
    await field.click();
    await field.fill(text);
    await page.keyboard.press('Enter');
    await reset.focus(); // leave the field: it shows the "Shown as" text again
  };
  await type('1.50');
  await expect(field).toHaveValue('1.50 Hz');
  await type('9');
  await expect(field).toHaveValue('2.00 Hz');
  await type('abc');
  await expect(field).toHaveValue('2.00 Hz');
  await reset.click();
  await expect(field).toHaveValue('0.83 Hz');

  // Up / Down step by 0.01 Hz.
  await field.focus();
  await page.keyboard.press('ArrowUp');
  await reset.focus();
  await expect(field).toHaveValue('0.84 Hz');
  await type('1.50');
  await expect(field).toHaveValue('1.50 Hz');
  await page.getByTestId('service-close').click();
  await expect(h.editedDot(page)).toHaveCount(0); // a trim change does not set EDITED

  await h.reload(page);
  await h.openSettings(page);
  await page.getByTestId('settings-service').click();
  await page.getByTestId('service-back').focus(); // the first field has focus on open and shows its typed text
  await expect(page.getByTestId('trim-input-trim_slow_high')).toHaveValue('1.50 Hz');
  await expect(page.getByTestId('trim-input-trim_slow_low')).toHaveValue('0.70 Hz');
  await page.getByTestId('service-reset-all').click();
  await expect(page.getByTestId('trim-input-trim_slow_high')).toHaveValue('0.83 Hz');
  await expect(page.getByTestId('trim-input-trim_law')).toHaveValue('3.0 dB/step');
});
