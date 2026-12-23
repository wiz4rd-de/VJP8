// The MIDI window (§5.8, R-M5) through the real UI: AC-SC4, AC-F13.2 and the way into learn mode and back (R-U5).
import { expect, test, type Page } from '@playwright/test';
import fs from 'node:fs';
import { SECTIONS } from '../../src/layout';
import { controlKey } from '../../src/midi/controls';
import { MIDI_MOCK, api, chooseFile, control, dropFiles, enterLearn, midiWindow as win, protect, start } from './helpers';

type Entry = { cc: number; control: string; mode: string };
const mapOf = async (page: Page) => (await api(page).view()).midiMap;
const button = (page: Page, name: string) => win(page).getByRole('button', { name, exact: true });
const press = (page: Page, name: string) => button(page, name).click();
const notice = (page: Page) => win(page).getByRole('status');
const question = (page: Page) => win(page).locator('.question');
const activeMap = (page: Page) => win(page).locator('[data-active-map]');
const row = (page: Page, key: string) => win(page).locator(`[data-assignment="${key}"]`);
const file = (name: string, map: Entry[] = [{ cc: 33, control: 'env1_a', mode: 'value' }]) =>
  JSON.stringify({ vsx8midi: 1, name, map });
// The library as the window lists it: names, with what the marks say.
const listed = (page: Page) =>
  win(page).getByRole('list', { name: 'Presets' }).getByRole('listitem')
    .evaluateAll((rows) => rows.map((r) => [...r.children].map((c) => c.textContent).filter(Boolean).join('|')));
const library = (page: Page, op: string, ...args: unknown[]) =>
  page.evaluate(([o, a]) => (window as any).__vsx8Test.midiPresets[o as string](...(a as unknown[])), [op, args] as const);
const stored = async (page: Page, name: string) =>
  (await library(page, 'list')).presets.find((p: { name: string }) => p.name === name)?.map;

async function openWindow(page: Page) {
  await start(page);
  await control(page, 'midi').click();
  await expect(win(page)).toBeVisible();
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory|active']);
}
async function clear(page: Page, key: string) {
  await row(page, key).getByRole('button').click();
  await expect(row(page, key)).toHaveCount(0);
}
async function saveAs(page: Page, name: string) {
  await press(page, 'Save as…');
  await win(page).getByRole('textbox').fill(name);
  await page.keyboard.press('Enter');
}
// Presses a button that asks, and cancels the question: nothing changes.
async function cancelled(page: Page, name: string, text: string) {
  const before = [await mapOf(page), await library(page, 'list')];
  await press(page, name);
  await expect(question(page)).toHaveText(text);
  await expect(button(page, 'Learn')).toBeDisabled();  // everything else waits for the answer
  await press(page, 'Cancel');
  await expect(question(page)).toHaveCount(0);
  await page.waitForTimeout(100);
  expect([await mapOf(page), await library(page, 'list')]).toEqual(before);
}

test('AC-SC4 save, save as and load, with the questions', async ({ page }) => {
  await openWindow(page);
  await expect(activeMap(page)).toHaveText('Active map: VSX-8 classic');
  await expect(button(page, 'Save')).toBeDisabled();
  // an edited factory preset: Save stays off, Save as… takes it
  await clear(page, 'vcf_freq');
  await expect(activeMap(page)).toHaveText('Active map: VSX-8 classic (edited)');
  await expect(button(page, 'Save')).toBeDisabled();
  await cancelled(page, 'Load', 'Load “VSX-8 classic”? The active map has unsaved changes.');
  await saveAs(page, 'VSX-8 Classic');
  await expect(question(page)).toHaveText('“VSX-8 classic” is a factory preset. Another name:');
  await win(page).getByRole('textbox').fill('My Oxygen');
  await win(page).locator('.prompt').getByRole('button', { name: 'Save' }).click();
  await expect(notice(page)).toHaveText('Saved “My Oxygen”');
  await expect(activeMap(page)).toHaveText('Active map: My Oxygen');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', 'My Oxygen|active']);
  await expect(button(page, 'Save')).toBeDisabled();  // nothing to save
  // nothing would be lost: loading does not ask
  await press(page, 'VSX-8 classic');
  await press(page, 'Load');
  await expect(notice(page)).toHaveText('Loaded “VSX-8 classic”');
  await expect(row(page, 'vcf_freq')).toHaveCount(1);
  await button(page, 'My Oxygen').dblclick();
  await expect(notice(page)).toHaveText('Loaded “My Oxygen”');
  await expect(row(page, 'vcf_freq')).toHaveCount(0);
  // Save over the preset of that name
  await clear(page, 'vcf_res');
  await expect(activeMap(page)).toHaveText('Active map: My Oxygen (edited)');
  await cancelled(page, 'Save', 'Replace the preset “My Oxygen” with the active map?');
  await press(page, 'Save');
  await press(page, 'Replace');
  await expect(notice(page)).toHaveText('Saved “My Oxygen”');
  await expect(activeMap(page)).toHaveText('Active map: My Oxygen');
  expect((await stored(page, 'My Oxygen')).vcf_res).toBeUndefined();
  // Save as… under a name in use asks too, without regard to case
  await saveAs(page, 'my oxygen');
  await expect(question(page)).toHaveText('Replace the preset “My Oxygen” with the active map?');
  await press(page, 'Cancel');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', 'My Oxygen|active']);
  // a confirmed Load drops the changes
  await clear(page, 'hpf');
  await press(page, 'Load');
  await win(page).locator('.prompt').getByRole('button', { name: 'Load' }).click();
  await expect(notice(page)).toHaveText('Loaded “My Oxygen”');
  await expect(row(page, 'hpf')).toHaveCount(1);
});

test('AC-SC4 a double-click answers no question and clears one row; names keep their spaces', async ({ page }) => {
  await openWindow(page);
  const twice = async (b: ReturnType<typeof button>) => {
    const p = (await b.boundingBox())!;
    await page.mouse.move(p.x + p.width / 2, p.y + p.height / 2);
    for (const clickCount of [1, 2]) {
      await page.mouse.down({ clickCount });
      await page.mouse.up({ clickCount });
      await page.waitForTimeout(150);
    }
  };
  const inPrompt = (name: string) => win(page).locator('.prompt').getByRole('button', { name });
  const name = 'Oxygen 49 P01 studio';  // its question puts Replace where Save was
  await saveAs(page, name);
  await expect(notice(page)).toHaveText(`Saved “${name}”`);
  const rows = win(page).locator('[data-assignment]');
  const count = await rows.count();
  await twice(button(page, 'Clear BALANCE'));
  await expect(rows).toHaveCount(count - 1);
  await press(page, 'Save as…');
  await win(page).getByRole('textbox').fill(name);
  const save = (await inPrompt('Save').boundingBox())!;
  await twice(inPrompt('Save'));
  await expect(question(page)).toHaveText(`Replace the preset “${name}” with the active map?`);
  const replace = (await inPrompt('Replace').boundingBox())!;
  const x = save.x + save.width / 2;
  expect(x > replace.x && x < replace.x + replace.width).toBe(true);  // the second click did land on it
  expect((await stored(page, name)).balance).toBeDefined();
  await press(page, 'Cancel');
  for (const n of ['A B', 'A  B']) await library(page, 'save', n);
  await press(page, 'Load');  // reads the list again
  const width = async (n: string) =>
    win(page).locator('.pick').evaluateAll((els, t) => {
      const r = document.createRange();
      r.selectNodeContents(els.find((e) => e.textContent === t)!);
      return r.getBoundingClientRect().width;
    }, n);
  await expect.poll(async () => (await listed(page)).length).toBe(4);
  expect(await width('A  B')).toBeGreaterThan(await width('A B'));
});

test('AC-SC4 rename and delete; a map whose preset is gone', async ({ page }) => {
  await openWindow(page);
  for (const b of ['Rename', 'Delete']) await expect(button(page, b)).toBeDisabled();  // a factory preset
  await library(page, 'save', 'Other');
  await saveAs(page, 'Stage');
  await expect(notice(page)).toHaveText('Saved “Stage”');
  await expect(activeMap(page)).toHaveText('Active map: Stage');
  // a name in use is refused and asks for another one
  await cancelled(page, 'Rename', 'New name for “Stage”:');
  await press(page, 'Rename');
  const field = win(page).getByRole('textbox');
  await expect(field).toHaveValue('Stage');
  await expect(field).toHaveAttribute('maxlength', '24');
  await field.fill('other');
  await page.keyboard.press('Enter');
  await expect(question(page)).toHaveText('There is already a preset “Other”. Another name:');
  await field.fill('  ');
  await page.keyboard.press('Enter');
  await expect(question(page)).toHaveText('Enter a name:');
  await field.fill('<b>Live</b> é');  // a name is text, never markup
  await page.keyboard.press('Enter');
  await expect(notice(page)).toHaveText('Renamed “Stage” to “<b>Live</b> ?”');
  await expect(activeMap(page)).toHaveText('Active map: <b>Live</b> ?');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', '<b>Live</b> ?|active', 'Other']);
  // delete the active map's preset: the map stays
  await clear(page, 'vcf_freq');
  await cancelled(page, 'Delete', 'Delete the preset “<b>Live</b> ?”? The active map stays.');
  await press(page, 'Delete');
  await win(page).locator('.prompt').getByRole('button', { name: 'Delete' }).click();
  await expect(notice(page)).toHaveText('Deleted “<b>Live</b> ?”');
  await expect(activeMap(page)).toHaveText('Active map: <b>Live</b> ? (not saved)');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', 'Other']);
  await expect(row(page, 'vcf_freq')).toHaveCount(0);
  // it counts as unsaved, and Save stores it again without a question
  await cancelled(page, 'Load', 'Load “VSX-8 classic”? The active map has unsaved changes.');
  await press(page, 'Save');
  await expect(notice(page)).toHaveText('Saved “<b>Live</b> ?”');
  await expect(activeMap(page)).toHaveText('Active map: <b>Live</b> ?');
  // delete a preset that is not the active map's: the active map and its name stay
  await library(page, 'save', '<b>Live</b> ?', true);
  const active = await mapOf(page);
  await press(page, 'Other');
  await cancelled(page, 'Delete', 'Delete the preset “Other”?');
  await press(page, 'Delete');
  await win(page).locator('.prompt').getByRole('button', { name: 'Delete' }).click();
  await expect(notice(page)).toHaveText('Deleted “Other”');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', '<b>Live</b> ?|active']);
  expect(await mapOf(page)).toEqual(active);
  await expect(activeMap(page)).toHaveText('Active map: <b>Live</b> ?');
  // a preset that another tab deleted meanwhile
  await library(page, 'import', { file: 'x', text: file('Other') });
  await press(page, 'Rename');  // any operation reads the list again
  await page.keyboard.press('Enter');
  await press(page, 'Other');
  await library(page, 'delete', 'Other');
  await press(page, 'Load');
  await expect(notice(page)).toHaveText('“Other” is no longer there.');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory', '<b>Live</b> ?|active']);
});

test('AC-SC4 change a mode and clear rows, down to the empty map', async ({ page }) => {
  await start(page);
  const map: Entry[] = [{ cc: 20, control: 'porta_mode', mode: 'value' }, { cc: 21, control: 'btn_write', mode: 'value' },
    { cc: 22, control: 'lfo_wave', mode: 'value' }, { cc: 23, control: 'volume', mode: 'value' }];
  await library(page, 'import', { file: 'x', text: file('Four', map) });
  await library(page, 'load', 'Four');
  await control(page, 'midi').click();
  // panel order, names, CCs, and a choice only where there is one
  const rows = win(page).locator('[data-assignment]');
  await expect.poll(() => rows.evaluateAll((els) => els.map((e) => [e.children[0], e.children[1]].map((c) => c.textContent).join('|'))))
    .toEqual(['VOLUME|CC 23', 'LFO WAVE FORM|CC 22', 'WRITE|CC 21', 'PORTAMENTO MODE|CC 20']);
  await expect(row(page, 'volume').getByRole('combobox')).toHaveCount(0);
  await expect(row(page, 'btn_write').getByRole('combobox')).toHaveCount(0);
  await expect(row(page, 'lfo_wave').getByRole('option')).toHaveText(['Value', 'Step']);
  await expect(row(page, 'porta_mode').getByRole('option')).toHaveText(['Value', 'Step', 'On/Off']);
  await win(page).getByRole('combobox', { name: 'Mode of LFO WAVE FORM' }).selectOption('Step');
  await win(page).getByRole('combobox', { name: 'Mode of PORTAMENTO MODE' }).selectOption('On/Off');
  await expect.poll(async () => (await mapOf(page)).map).toEqual({ volume: { cc: 23, mode: 'value' }, lfo_wave: { cc: 22, mode: 'step' },
    btn_write: { cc: 21, mode: 'value' }, porta_mode: { cc: 20, mode: 'onoff' } });
  await expect(activeMap(page)).toHaveText('Active map: Four (edited)');
  // the focus goes to the row that takes the place of the one cleared
  await button(page, 'Clear LFO WAVE FORM').focus();
  await page.keyboard.press('Enter');
  await expect(row(page, 'lfo_wave')).toHaveCount(0);
  await expect(button(page, 'Clear WRITE')).toBeFocused();
  for (const key of ['porta_mode', 'btn_write', 'volume']) await clear(page, key);
  await expect(win(page).getByText('No assignments. Press Learn to start.')).toBeVisible();
  expect((await mapOf(page)).map).toEqual({});
  expect(await win(page).evaluate((w) => w.contains(document.activeElement))).toBe(true);
});

test('AC-SC4 import and export', async ({ page }) => {
  await openWindow(page);
  const active = await mapOf(page);
  const pick = (name: string, text: string | null) => chooseFile(page, () => press(page, 'Import…'), name, text);
  await pick('ox.vsx8midi', file('Oxygen'));
  await expect(notice(page)).toHaveText('Imported “Oxygen”');
  expect(await mapOf(page)).toEqual(active);  // the active map stays
  const before = [await mapOf(page), await library(page, 'list')];
  await pick('', null);  // Cancel changes nothing
  await page.waitForTimeout(100);
  expect([await mapOf(page), await library(page, 'list')]).toEqual(before);
  await expect(question(page)).toHaveCount(0);
  await pick(`${'long'.repeat(12)}.vsx8midi`, '{"vsx8": 2}');
  await expect(notice(page)).toHaveText(`Not a VSX-8 MIDI map: ${'long'.repeat(5)}…nglonglong.vsx8midi`);
  // a name in use: Cancel, another name, Replace; the file dialog does not open again
  const other = file('OXYGEN', [{ cc: 34, control: 'env1_d', mode: 'value' }]);
  await pick('ox.vsx8midi', other);
  await expect(question(page)).toHaveText('There is already a preset “Oxygen”.');
  await press(page, 'Cancel');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory|active', 'Oxygen']);
  expect(Object.keys(await stored(page, 'Oxygen'))).toEqual(['env1_a']);
  await pick('ox.vsx8midi', other);
  await press(page, 'Other name…');
  await win(page).getByRole('textbox').fill('Second');
  await page.keyboard.press('Enter');
  await expect(notice(page)).toHaveText('Imported “Second”');
  await pick('ox.vsx8midi', other);
  await press(page, 'Replace');
  await expect(notice(page)).toHaveText('Imported “OXYGEN”');
  expect(Object.keys(await stored(page, 'OXYGEN'))).toEqual(['env1_d']);
  // a factory preset's name needs another one; one in use then asks for that name
  await pick('classic.vsx8midi', file('VSX-8 classic'));
  await expect(question(page)).toHaveText('“VSX-8 classic” is a factory preset. Another name:');
  await win(page).getByRole('textbox').fill('second');
  await page.keyboard.press('Enter');
  await expect(question(page)).toHaveText('There is already a preset “Second”.');
  await press(page, 'Replace');
  await expect(notice(page)).toHaveText('Imported “second”');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory|active', 'OXYGEN', 'second']);
  // Export: the chosen preset, or the active map with its unsaved changes
  const exported = async (name: string) => {
    const download = page.waitForEvent('download');
    await press(page, name);
    return JSON.parse(fs.readFileSync(await (await download).path(), 'utf8'));
  };
  expect(await exported('Export preset…')).toEqual({ vsx8midi: 1, name: 'second', map: [{ cc: 33, control: 'env1_a', mode: 'value' }] });
  await expect(notice(page)).toHaveText('Exported second.vsx8midi');
  await clear(page, 'vcf_freq');
  const own = await exported('Export active map…');
  await expect(notice(page)).toHaveText('Exported VSX-8 classic.vsx8midi');
  expect(own.map).toHaveLength(Object.keys(active.map).length - 1);
  expect(own.map.some((e: Entry) => e.control === 'vcf_freq')).toBe(false);
});

test('AC-SC4 without storage the window says so and the active map still works', async ({ page }) => {
  await page.addInitScript(() => Object.defineProperty(window, 'indexedDB', { get: () => undefined, configurable: true }));
  await openWindow(page);
  await expect(win(page).getByText('Could not read browser storage')).toBeVisible();
  await clear(page, 'vcf_freq');
  await saveAs(page, 'X');
  await expect(notice(page)).toHaveText('Could not write browser storage');
  await expect(activeMap(page)).toHaveText('Active map: VSX-8 classic (edited)');
  const download = page.waitForEvent('download');
  await press(page, 'Export active map…');
  await download;
});

test('AC-SC4 all 95 controls and long names stay inside the window', async ({ page }) => {
  await start(page);
  const keys = SECTIONS.flatMap((s) => s.controls).map((c) => controlKey(c.id)).filter(Boolean);
  const ccs = Array.from({ length: 120 }, (_, i) => i).filter((n) => ![0, 32, 64].includes(n));
  const long = 'W'.repeat(24);
  await library(page, 'import', { file: 'x', text: file(long, keys.map((k, i) => ({ cc: ccs[i], control: k, mode: 'value' }))) });
  for (let i = 0; i < 12; i++) await library(page, 'save', `Preset ${i}`);
  await library(page, 'load', long);
  await control(page, 'midi').click();
  await expect(win(page).locator('[data-assignment]')).toHaveCount(95);
  expect(await win(page).locator('[data-assignment]').evaluateAll((els) => els.map((e) => (e as HTMLElement).dataset.assignment))).toEqual(keys);
  // a mode choice for the switches and rotaries only
  const choice = SECTIONS.flatMap((s) => s.controls).filter((c) => ['switch', 'rotary'].includes(c.kind)).map((c) => controlKey(c.id));
  expect(await win(page).locator('[data-assignment]:has(select)').evaluateAll((els) => els.map((e) => (e as HTMLElement).dataset.assignment))).toEqual(choice);
  await expect(button(page, long)).toBeInViewport();  // the active preset is in sight
  await clear(page, 'volume');
  await press(page, 'Rename');
  // nothing sticks out of the window, and the question line holds its parts on the bottom line
  const out = await win(page).evaluate((w) => {
    const box = w.getBoundingClientRect();
    return [...w.querySelectorAll('button, input, select, span, h2, h3')].filter((e) => {
      const r = e.getBoundingClientRect();
      return r.left < box.left || r.right > box.right || (!e.closest('.list') && (r.top < box.top || r.bottom > box.bottom));
    }).map((e) => e.textContent);
  });
  expect(out).toEqual([]);
  const close = (await button(page, 'Close').boundingBox())!;
  const cancel = (await button(page, 'Cancel').boundingBox())!;
  expect(cancel.x + cancel.width).toBeLessThan(close.x);
});

test('AC-SC4 focus: a question takes it, Esc cancels it first, and the MIDI button gets it back', async ({ page }) => {
  await openWindow(page);
  await saveAs(page, 'Mine');
  await expect(notice(page)).toHaveText('Saved “Mine”');
  await expect(button(page, 'Save as…')).toBeFocused();
  await button(page, 'Delete').focus();
  await page.keyboard.press('Enter');
  await expect(button(page, 'Cancel')).toBeFocused();
  // Tab stays in the question and Close
  for (const name of ['Close', 'Delete', 'Cancel']) {
    await page.keyboard.press('Tab');
    await expect(win(page).locator(':focus')).toHaveText(name);
  }
  await page.keyboard.press('Escape');
  await expect(question(page)).toHaveCount(0);
  await expect(button(page, 'Delete')).toBeFocused();
  // the preset deleted, its button is off: the focus goes to the preset now chosen
  await page.keyboard.press('Enter');
  await page.keyboard.press('Shift+Tab');
  await page.keyboard.press('Enter');
  await expect(notice(page)).toHaveText('Deleted “Mine”');
  await expect(button(page, 'VSX-8 classic')).toBeFocused();
  await page.keyboard.press('Escape');
  await expect(win(page)).toHaveCount(0);
  await expect(control(page, 'midi')).toBeFocused();
  // a click outside closes it too, with a question open
  await control(page, 'midi').click();
  await press(page, 'Save as…');
  await page.mouse.click(30, 630);
  await expect(win(page)).toHaveCount(0);
  await expect(control(page, 'midi')).toBeFocused();
  expect((await library(page, 'list')).presets).toHaveLength(1);
});

test('AC-SC4 a held Enter or Esc acts once; typing in the name field plays nothing', async ({ page }) => {
  await start(page);
  await control(page, 'midi').focus();
  for (let i = 0; i < 4; i++) await page.keyboard.down('Enter');  // auto-repeat: Learn has the focus after the first
  await page.keyboard.up('Enter');
  await expect(win(page)).toBeVisible();
  await expect(page.locator('[data-badge]')).toHaveCount(0);
  await button(page, 'Save as…').focus();
  for (let i = 0; i < 4; i++) await page.keyboard.down('Enter');
  await page.keyboard.up('Enter');
  const field = win(page).getByRole('textbox');
  await expect(field).toBeFocused();
  await page.keyboard.type('asdm m');  // note keys, the play toggle and the hold pedal
  await expect(field).toHaveValue('asdm m');
  const v = await api(page).view();
  expect([v.settings.keyboardPlay, v.pedal]).toEqual([1, false]);
  await expect.poll(() => api(page).rms()).toBeLessThan(-80);
  for (let i = 0; i < 4; i++) await page.keyboard.down('Escape');  // cancels the question and no more
  await page.keyboard.up('Escape');
  await expect(field).toHaveCount(0);
  await expect(win(page)).toBeVisible();
});

test('AC-U5.1 Learn closes the window; Esc and the MIDI button return to it with the new assignment', async ({ page }) => {
  await page.addInitScript(MIDI_MOCK);
  await openWindow(page);
  await expect(control(page, 'midi')).not.toHaveClass(/lit/);
  await press(page, 'Learn');
  await expect(win(page)).toHaveCount(0);
  await expect(page.locator('[data-badge]')).toHaveCount(95);
  await expect(control(page, 'midi')).toHaveClass(/lit/);
  await control(page, 'bendVco').click();
  await expect.poll(async () => (await api(page).view()).midiLearn.armed).toBe('bend_vco');
  await page.evaluate(() => (window as any).__midiMock.inject([0xb0, 33, 10]));
  await expect(page.locator('[data-badge="bendVco"]')).toHaveText('33');
  for (let i = 0; i < 3; i++) await page.keyboard.down('Escape');  // a held Esc does not close the window again
  await page.keyboard.up('Escape');
  await expect(win(page)).toBeVisible();
  await expect(page.locator('[data-badge]')).toHaveCount(0);
  await expect(row(page, 'bend_vco')).toContainText('CC 33');
  await expect(activeMap(page)).toHaveText('Active map: VSX-8 classic (edited)');
  await press(page, 'Learn');
  await control(page, 'midi').click();
  await expect(win(page)).toBeVisible();
  await expect(control(page, 'midi')).not.toHaveClass(/lit/);
  await page.keyboard.press('Escape');
  await expect(control(page, 'midi')).toBeFocused();
});

test('AC-F13.2 a dropped controller map opens the MIDI window; other files the bank manager', async ({ page }) => {
  await start(page);
  const bank = page.getByRole('dialog', { name: 'Bank manager' });
  const before = await mapOf(page);
  await dropFiles(page, [{ name: 'a.vsx8midi', text: file('A') }, { name: 'b.vsx8midi', text: file('B') }]);
  await expect(notice(page)).toHaveText('Imported “A”');
  await expect.poll(() => listed(page)).toEqual(['VSX-8 classic|factory|active', 'A']);  // only the first file; not loaded
  expect(await mapOf(page)).toEqual(before);
  // into the open window, with a question pending: the question is cancelled
  await press(page, 'Delete');
  await dropFiles(page, [{ name: 'C.VSX8MIDI', text: file('C') }]);
  await expect(notice(page)).toHaveText('Imported “C”');
  await expect(question(page)).toHaveCount(0);
  await dropFiles(page, [{ name: 'c.vsx8midi', text: file('C') }]);
  await expect(question(page)).toHaveText('There is already a preset “C”.');
  // patch and bank files go to the bank manager, also from here
  for (const name of ['x.vsx8', 'x.vsx8bank']) {
    if (name === 'x.vsx8bank') {
      await page.keyboard.press('Escape');
      await control(page, 'midi').click();
      await expect(win(page)).toBeVisible();
    }
    await dropFiles(page, [{ name, text: 'x' }]);
    await expect(bank.getByRole('status')).toHaveText(`Not a VSX-8 file: ${name}`);
    await expect(win(page)).toHaveCount(0);
  }
  // from the bank manager and from learn mode to the window
  await protect(page, false);
  await bank.locator('[data-name-cell="1"]').dblclick();
  await page.keyboard.type('TYPED');
  await dropFiles(page, [{ name: 'd.vsx8midi', text: '{}' }]);
  await expect(notice(page)).toHaveText('Not a VSX-8 MIDI map: d.vsx8midi');
  await expect(bank).toHaveCount(0);
  await expect.poll(async () => (await api(page).view()).names[1]).toBe('TYPED');  // the rename in progress is kept
  await page.keyboard.press('Escape');
  await expect(control(page, 'midi')).toBeFocused();
  await enterLearn(page);
  await dropFiles(page, [{ name: 'd.vsx8midi', text: file('D') }]);
  await expect(notice(page)).toHaveText('Imported “D”');
  await expect(page.locator('[data-badge]')).toHaveCount(0);
});
