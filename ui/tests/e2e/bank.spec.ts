// The bank manager and files through the real UI (AC-F13.1, §5.5, F-13), and Er on the load path (AC-D4.1).
import { expect, test, type Page } from '@playwright/test';
import fs from 'node:fs';
import { LED } from '../../src/layout';
import { api, control, display, led, protect, start } from './helpers';

const view = (page: Page) => api(page).view();
const bank = (page: Page) => page.getByRole('dialog', { name: 'Bank manager' });
const notice = (page: Page) => bank(page).getByRole('status');
// The name the page asked the browser to save; WebKit on Linux replaces spaces in its suggested name.
async function exportName(page: Page, d: { suggestedFilename(): string }) {
  const requested = await page.evaluate(() => (window as any).__vsx8Test.lastExport());
  expect([requested, requested.replace(/ /g, '_')]).toContain(d.suggestedFilename());
  return requested;
}

function patchFile(name: string, cutoff: number): string {
  const bytes = [128, 0, 0, 0, 0, 0, 85, 128, 0, 0, cutoff, 0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 0, 255, 0];
  const sw = { lfo_wave: 0, mod_dest: 1, pwm_mode: 1, vco1_range: 1, vco1_wave: 1, sync: 0, vco2_mode: 0, vco2_wave: 1,
    vcf_slope: 1, vcf_env_sel: 0, vca_lfo: 0, env1_kf: 0, env1_pol: 0, env2_kf: 0 };
  return JSON.stringify({ vsx8: 2, name, bytes, switches: sw }, null, 2) + '\n';
}

async function chooseFile(page: Page, open: () => Promise<void>, name: string, text: string | null) {
  const chooser = page.waitForEvent('filechooser');
  await open();
  const fc = await chooser;
  if (text === null) await fc.setFiles([]);  // Cancel
  else await fc.setFiles({ name, mimeType: 'application/json', buffer: Buffer.from(text) });
}

async function dropFiles(page: Page, files: { name: string; text: string }[]) {
  await page.evaluate((fs) => {
    const dt = new DataTransfer();
    for (const f of fs) dt.items.add(new File([f.text], f.name, { type: 'application/json' }));
    window.dispatchEvent(new DragEvent('dragover', { dataTransfer: dt, bubbles: true, cancelable: true }));
    window.dispatchEvent(new DragEvent('drop', { dataTransfer: dt, bubbles: true, cancelable: true }));
  }, files);
}

async function dragRow(page: Page, from: string, to: string) {
  const a = (await page.locator(from).boundingBox())!;
  const b = (await page.locator(to).boundingBox())!;
  await page.mouse.move(a.x + a.width / 2, a.y + a.height / 2);
  await page.mouse.down();
  await page.mouse.move(a.x + a.width / 2, a.y + a.height / 2 + 5, { steps: 3 });
  await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2, { steps: 8 });
  await page.mouse.up();
}

test('AC-F13.1 the bank manager and files', async ({ page }) => {
  await start(page);
  await control(page, 'bank').click();
  await expect(bank(page)).toBeVisible();

  // Load a .vsx8: the panel half's edit buffer, Manual, CLEAN; notice; DATA CHECK
  await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), 'lead.vsx8', patchFile('LEAD', 77));
  await expect(notice(page)).toHaveText('Loaded lead.vsx8');
  await expect.poll(async () => (await view(page)).upper.name).toBe('LEAD');  // the view follows the notice
  let v = await view(page);
  expect(v.upper.name).toBe('LEAD');
  expect(v.upper.b[10]).toBe(77);
  expect(v.upper.manual).toBe(true);
  expect(v.upper.edited).toBe(false);
  expect(await led(page, LED.DATA_CHECK)).toBe(true);

  // Export the bank (download), then load it back protected / not
  const dl = page.waitForEvent('download');
  await bank(page).getByRole('button', { name: 'Export bank' }).click();
  const d = await dl;
  expect(await exportName(page, d)).toBe('VSX-8 bank.vsx8bank');
  const bankText = fs.readFileSync(await d.path(), 'utf8');
  await expect(notice(page)).toHaveText('Exported VSX-8 bank.vsx8bank');
  const changed = bankText.replace('"name": "BRASS"', '"name": "BRASSY"');
  await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), 'mine.vsx8bank', changed);
  await expect(notice(page)).toHaveText('Memory is protected.');
  await expect.poll(() => display(page)).toBe('__Pr');
  expect((await view(page)).names[1]).toBe('BRASS');
  await protect(page, false);
  await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), 'mine.vsx8bank', changed);
  await expect(notice(page)).toHaveText('Loaded mine.vsx8bank');
  await expect.poll(async () => (await view(page)).names[1]).toBe('BRASSY');
  expect((await view(page)).upper.name).toBe('LEAD');  // edit buffers unchanged

  // Rename protected / not
  await protect(page, true);
  await bank(page).locator('[data-name-cell="1"]').dblclick();
  await page.keyboard.press('ControlOrMeta+a');
  await page.keyboard.type('é😀abcdefghijklm');
  await page.keyboard.press('Enter');
  await expect(notice(page)).toHaveText('Memory is protected.');
  expect((await view(page)).names[1]).toBe('BRASSY');
  await protect(page, false);
  await bank(page).locator('[data-name-cell="1"]').dblclick();
  await page.keyboard.press('ControlOrMeta+a');
  await page.keyboard.type('é😀abcdefghijklm');
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await view(page)).names[1]).toBe('??abcdefghij');

  // Drag row 2 onto row 9: patch and name copied; edit buffers and current slots unchanged
  const before = await view(page);
  await dragRow(page, '[data-slot-cell="1"]', '[data-slot="8"]');
  await expect.poll(async () => (await view(page)).names[8]).toBe('??abcdefghij');
  expect((await view(page)).upper.slot).toBe(before.upper.slot);
  // Drag a row onto the edit-buffer target: patch and name, Manual
  await dragRow(page, '[data-slot-cell="4"]', '[data-edit-target]');
  await expect.poll(async () => (await view(page)).upper.name).toBe('BASS');
  expect((await view(page)).upper.manual).toBe(true);
  // Double-click a preset row recalls it
  await bank(page).locator('[data-preset="4"]').dblclick();
  await expect.poll(async () => (await view(page)).perf.keyMode).toBe(0);

  // Export patch
  const dl2 = page.waitForEvent('download');
  await bank(page).getByRole('button', { name: 'Export patch' }).click();
  expect(await exportName(page, await dl2)).toBe(`${(await view(page)).upper.name.replace(/[^A-Za-z0-9 _-]/g, '_') || 'patch'}.vsx8`);

  // A .wav: not a VSX-8 file, Er
  await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), 'sound.wav', 'RIFF....WAVE');
  await expect(notice(page)).toHaveText('Not a VSX-8 file: sound.wav');
  await expect.poll(() => display(page)).toBe('__Er');
  // Cancel in the file dialog changes nothing
  const v1 = await view(page);
  await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), '', null);
  await page.waitForTimeout(300);
  const v2 = await view(page);
  expect(v2.upper).toEqual(v1.upper);
  expect(v2.names).toEqual(v1.names);
  await bank(page).getByRole('button', { name: 'Close' }).click();
  await expect(bank(page)).toBeHidden();

  // Two files dropped: only the first is used; the bank manager opens to show the result
  await dropFiles(page, [{ name: 'first.vsx8', text: patchFile('FIRST', 11) }, { name: 'second.vsx8', text: patchFile('SECOND', 22) }]);
  await expect(bank(page)).toBeVisible();
  await expect(notice(page)).toHaveText('Loaded first.vsx8');
  await expect.poll(async () => (await view(page)).upper.name).toBe('FIRST');
  await page.keyboard.press('Escape');

  // TAPE MEMORY with the bank manager closed: SAVE exports the bank, VERIFY opens, LOAD opens the dialog
  const dl3 = page.waitForEvent('download');
  await control(page, 'tapeSave').click();
  await expect(bank(page)).toBeVisible();
  expect(await exportName(page, await dl3)).toBe('VSX-8 bank.vsx8bank');
  await page.keyboard.press('Escape');
  await control(page, 'tapeVerify').click();
  await expect(bank(page)).toBeVisible();
  await page.keyboard.press('Escape');
  await chooseFile(page, () => control(page, 'tapeLoad').click(), 'tape.vsx8', patchFile('TAPE', 33));
  await expect(bank(page)).toBeVisible();
  await expect(notice(page)).toHaveText('Loaded tape.vsx8');
  // a click outside the overlay closes it
  await page.mouse.click(30, 30);
  await expect(bank(page)).toBeHidden();
});

// F-13: a file dropped while the bank manager is already open loads and shows its notice there,
// as it does with the manager closed.
test('AC-F13.1 a file dropped while the bank manager is open', async ({ page }) => {
  await start(page);
  await control(page, 'bank').click();
  await expect(bank(page)).toBeVisible();
  await dropFiles(page, [{ name: 'open.vsx8', text: patchFile('OPEN', 44) }]);
  await expect(notice(page)).toHaveText('Loaded open.vsx8');
  await expect.poll(async () => (await view(page)).upper.name).toBe('OPEN');
  expect((await view(page)).upper.b[10]).toBe(44);
  // a second drop into the still-open manager loads too
  await dropFiles(page, [{ name: 'again.vsx8', text: patchFile('AGAIN', 55) }]);
  await expect(notice(page)).toHaveText('Loaded again.vsx8');
  await expect.poll(async () => (await view(page)).upper.name).toBe('AGAIN');
});

// §5.5: the current slot of each half is marked U, L or UL, in WHOLE too (the Lower slot is kept, F-8).
test('AC-F13.1 the patch list marks the current slots of both halves', async ({ page }) => {
  await start(page);
  const mark = (row: number) => bank(page).locator(`[data-slot="${row}"] .mark`);
  expect((await view(page)).perf.keyMode).toBe(2);  // first run: WHOLE, both halves on slot 11
  await control(page, 'bank').click();
  await expect(mark(0)).toHaveText('UL');
  await page.keyboard.press('Escape');
  await control(page, 'keySplit').click();
  await control(page, 'panelLower').click();
  await control(page, 'patch2').click();
  await control(page, 'patch1').click();  // Lower on slot 21
  await expect.poll(async () => (await view(page)).lower.slot).toBe(8);
  await control(page, 'keyWhole').click();
  await control(page, 'bank').click();
  await expect(mark(0)).toHaveText('U');
  await expect(mark(8)).toHaveText('L');
  await expect(mark(1)).toHaveText('');
});

test('AC-D4.1 malformed files show Er through the load path', async ({ page }) => {
  await start(page);
  await control(page, 'bank').click();
  const good = patchFile('OK', 10);
  const cases: [string, string][] = [
    ['empty.vsx8', ''],
    ['big.vsx8', good + ' '.repeat(1 << 20)],
    ['v3.vsx8', good.replace('"vsx8": 2', '"vsx8": 3')],
    ['missing.vsx8', good.replace('"lfo_wave": 0,', '')],
    ['short.vsx8', good.replace('\n    10,', '')],
    ['byte256.vsx8', good.replace('\n    10,', '\n    256,')],
    ['float.vsx8', good.replace('\n    10,', '\n    1.5,')],
  ];
  for (const [name, text] of cases) {
    await chooseFile(page, () => bank(page).getByRole('button', { name: 'Load file…' }).click(), name, text);
    await expect(notice(page), name).toHaveText(`Not a VSX-8 file: ${name}`);
    await expect.poll(() => display(page), { message: name }).toBe('__Er');
  }
});
