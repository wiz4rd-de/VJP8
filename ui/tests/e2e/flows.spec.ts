// The §6 flows through the real UI: F-3 .. F-14, display messages (AC-P3.2), shortcuts (AC-U2.1),
// and the keyboard behaviour that needs the page (AC-K2.1).
import { expect, test, type Page } from '@playwright/test';
import { LED } from '../../src/layout';
import { MIDI_MOCK, api, control, display, led, panelByte, protect, start } from './helpers';

const view = (page: Page) => api(page).view();
async function slot(page: Page, d1: number, d2: number) {
  await control(page, `patch${d1}`).click();
  await control(page, `patch${d2}`).click();
}
// One keyboard step on a focused control, waiting until the view shows the change.
async function nudge(page: Page, id: string, key: 'ArrowUp' | 'ArrowDown' = 'ArrowDown') {
  const before = JSON.stringify(await api(page).view());
  await control(page, id).focus();
  await page.keyboard.press(key);
  await expect.poll(async () => JSON.stringify(await api(page).view()) !== before).toBe(true);
}

test('AC-P3.2 a display message, hover, a panel input, a second message', async ({ page }) => {
  await start(page);
  await control(page, 'write').click();
  await control(page, 'presetB').click();  // memory protect is on: Pr
  await expect.poll(() => display(page)).toBe('__Pr');
  await control(page, 'vcfFreq').hover();   // hovering leaves the message
  await page.waitForTimeout(300);
  expect(await display(page)).toBe('__Pr');
  await api(page).send({ t: 'fileError' }); // a second message replaces it
  await expect.poll(() => display(page)).toBe('__Er');
  await nudge(page, 'vcfFreq');              // a panel input dismisses it and acts
  await expect.poll(() => display(page)).toBe('__1.1.');
  expect(await panelByte(page, 10)).toBe(254);
});

test('AC-F3.1 MANUAL', async ({ page }) => {
  await start(page);
  await slot(page, 1, 3);
  await expect.poll(async () => (await view(page)).upper.slot).toBe(2);
  await nudge(page, 'vcfRes', 'ArrowUp');
  const before = (await view(page)).upper.b;
  await control(page, 'manual').click();
  await expect.poll(() => display(page)).toBe('__--');
  const v = await view(page);
  expect(v.upper.edited).toBe(false);
  expect(v.upper.slot).toBe(2);
  expect(v.upper.b).toEqual(before);
  expect(await led(page, LED.MANUAL)).toBe(true);
});

test('AC-F4.1 slot selection with two digits', async ({ page }) => {
  await start(page);
  await slot(page, 1, 3);
  await expect.poll(async () => (await view(page)).upper.slot).toBe(2);
  await nudge(page, 'vcfRes', 'ArrowUp');
  await control(page, 'patch2').click();
  await expect.poll(() => display(page)).toBe('__2.-.');
  expect(await led(page, LED.PATCH1 + 1)).toBe(true);
  await control(page, 'patch7').click();
  await expect.poll(() => display(page)).toBe('__27');
  let v = await view(page);
  expect(v.upper.slot).toBe(14);
  expect(v.upper.edited).toBe(false);
  expect(v.upper.name).toBe(v.names[14]);
  await control(page, 'patch2').click();
  await page.waitForTimeout(6000);  // the digit is dropped after 5 s
  expect(await display(page)).toBe('__27');
  await control(page, 'patch2').click();
  await nudge(page, 'vcfFreq');      // a slider drops the digit and applies
  await expect.poll(() => display(page)).toBe('__2.7.');
  v = await view(page);
  expect(v.upper.b[10]).toBe(254);
});

test('AC-F5.1 a patch preset', async ({ page }) => {
  await start(page);
  await control(page, 'presetD').click();
  await expect.poll(() => display(page)).toBe('1512');
  const v = await view(page);
  expect(v.perf.keyMode).toBe(1);
  expect(v.perf.panelMode).toBe(1);
  expect(await led(page, LED.PRESET_A + 3)).toBe(true);
  await slot(page, 1, 8);
  await expect.poll(() => led(page, LED.PRESET_A + 3)).toBe(false);
});

test('AC-F6.1 and AC-F6.2 WRITE', async ({ page }) => {
  await start(page);
  await slot(page, 1, 2);
  await expect.poll(async () => (await view(page)).upper.slot).toBe(1);
  await nudge(page, 'vcfRes', 'ArrowUp');
  // protected
  await control(page, 'write').click();
  await control(page, 'patch4').click();
  await control(page, 'patch5').click();
  await expect.poll(() => display(page)).toBe('__Pr');
  expect((await view(page)).upper.slot).toBe(1);
  // not protected: slot 29 written with the name
  await protect(page, false);
  await control(page, 'write').click();
  // all PATCH NUMBER, PATCH PRESET and WRITE LEDs blink while armed
  await page.waitForTimeout(150);
  for (const l of [LED.PATCH1, LED.PATCH1 + 7, LED.PRESET_A, LED.PRESET_A + 7, LED.WRITE]) expect(await led(page, l)).toBe(true);
  await page.waitForTimeout(400);
  for (const l of [LED.PATCH1, LED.PRESET_A + 7, LED.WRITE]) expect(await led(page, l)).toBe(false);
  // a note sounds, still armed
  await page.keyboard.down('KeyA');
  await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
  await page.keyboard.up('KeyA');
  expect((await view(page)).writeArmed).toBe(true);
  await control(page, 'patch4').click();
  await control(page, 'patch5').click();
  await expect.poll(() => display(page)).toBe('__ok');
  let v = await view(page);
  expect(v.upper.slot).toBe(28);
  expect(v.upper.edited).toBe(false);
  expect(v.names[28]).toBe('BRASS');
  // preset B
  await page.waitForTimeout(2100);
  await control(page, 'write').click();
  await control(page, 'presetB').click();
  await expect.poll(() => display(page)).toBe('__ok');
  v = await view(page);
  expect(v.presets[1]).toEqual([2, 1, 29]);
  expect(await led(page, LED.PRESET_A + 1)).toBe(true);
  // armed: a first digit then 6 s keeps WRITE armed; a slider cancels and applies; WRITE again cancels
  await control(page, 'write').click();
  await control(page, 'patch3').click();
  await page.waitForTimeout(6000);
  v = await view(page);
  expect(v.writeArmed).toBe(true);
  expect(v.pending).toBe(0);
  await nudge(page, 'vcfFreq');
  await expect.poll(async () => (await view(page)).writeArmed).toBe(false);
  await control(page, 'write').click();
  await control(page, 'write').click();
  await expect.poll(async () => (await view(page)).writeArmed).toBe(false);
});

test('AC-F8.1 key modes from the panel', async ({ page }) => {
  await start(page);
  await control(page, 'keySplit').click();
  await control(page, 'panelLower').click();
  await slot(page, 2, 1);  // Lower on slot 9
  await control(page, 'holdUpper').click();
  await page.keyboard.down('KeyK');  // 72: Upper
  await page.keyboard.up('KeyK');
  await page.keyboard.down('KeyL');
  await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
  await control(page, 'keyWhole').click();
  await expect.poll(() => api(page).rms(), { timeout: 5000 }).toBeLessThan(-90);  // gates off, sustained released
  const v = await view(page);
  expect(v.perf.panelMode).toBe(1);
  expect(await display(page)).toMatch(/^__/);
  expect(v.perf.holdUpper).toBe(1);
  await page.keyboard.up('KeyL');
  await control(page, 'keySplit').click();
  await expect.poll(async () => (await view(page)).lower.slot).toBe(8);
});

test('AC-F9.1 split learn from the panel', async ({ page }) => {
  await start(page);
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  await expect.poll(() => display(page)).toBe('__SP');
  await page.keyboard.press('KeyX');  // octave up: base 72
  await page.keyboard.down('KeyA');   // note 72: learnt, silent
  await expect.poll(async () => (await view(page)).perf.splitPoint).toBe(72);
  await page.waitForTimeout(200);
  expect(await api(page).rms()).toBeLessThan(-90);
  await page.keyboard.up('KeyA');
  expect((await view(page)).splitLearn).toBe(false);
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  await expect.poll(async () => (await view(page)).splitLearn).toBe(false);
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  await nudge(page, 'vcfFreq');
  await expect.poll(async () => (await view(page)).splitLearn).toBe(false);
});

test('AC-F11.1 arpeggio buttons', async ({ page }) => {
  await start(page);
  await control(page, 'arpRange2').click();
  await control(page, 'arpMode0').click();  // UP
  await expect.poll(async () => (await view(page)).perf.arpMode).toBe(1);
  let v = await view(page);
  expect(v.perf.assign).toBe(3);
  expect(v.perf.arpRange).toBe(2);
  await control(page, 'assign2').click();   // POLY 1
  await control(page, 'arpMode1').click();  // DOWN
  await expect.poll(async () => (await view(page)).perf.arpMode).toBe(2);
  expect((await view(page)).perf.assign).toBe(2);
  await control(page, 'arpMode1').click();  // the lit one: off
  await expect.poll(async () => (await view(page)).perf.arpMode).toBe(0);
  v = await view(page);
  expect(v.perf.assign).toBe(2);
  expect(v.perf.arpRange).toBe(2);
});

test('AC-F12.1 TUNE lights its LED for 1 s', async ({ page }) => {
  await start(page);
  await control(page, 'tuneBtn').click();
  await expect.poll(() => led(page, LED.TUNE)).toBe(true);
  await page.waitForTimeout(1200);
  expect(await led(page, LED.TUNE)).toBe(false);
});

test('AC-F14.1 program changes from Web MIDI', async ({ page, browserName }) => {
  test.skip(browserName === 'webkit', 'Safari has no Web MIDI (§9.2): Chromium only');
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  await control(page, 'keySplit').click();
  await control(page, 'panelLower').click();
  await page.evaluate(() => (window as any).__midiMock.inject([0xc0, 9]));
  await expect.poll(async () => (await view(page)).lower.slot).toBe(9);
  await page.evaluate(() => (window as any).__midiMock.inject([0xc0, 67]));
  await expect.poll(async () => (await view(page)).lastPreset).toBe(3);
  const before = await view(page);
  await page.evaluate(() => (window as any).__midiMock.inject([0xc0, 100]));
  await page.waitForTimeout(200);
  const after = await view(page);
  expect(after.upper.slot).toBe(before.upper.slot);
  expect(after.lower.slot).toBe(before.lower.slot);
});

test('AC-U2.1 shortcuts', async ({ page }) => {
  await start(page);
  await page.keyboard.press('Alt+KeyB');
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toBeHidden();
  await page.keyboard.press('Alt+Comma');
  await expect(page.getByRole('dialog', { name: 'Settings' })).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(page.getByRole('dialog', { name: 'Settings' })).toBeHidden();
  await page.keyboard.press('Alt+KeyM');
  await expect.poll(async () => (await view(page)).upper.manual).toBe(true);
  await page.keyboard.press('Alt+KeyW');
  await expect.poll(async () => (await view(page)).writeArmed).toBe(true);
  await page.keyboard.press('Alt+KeyW');
  await page.keyboard.press('Alt+Digit2');
  await page.keyboard.press('Alt+Digit7');
  await expect.poll(async () => (await view(page)).upper.slot).toBe(14);
  // no shortcut played a note (Alt+M, W and the digits are no notes anyway; A with Alt is no note)
  await page.keyboard.down('Alt');
  await page.keyboard.down('KeyA');
  await page.waitForTimeout(300);
  expect(await api(page).rms()).toBeLessThan(-90);
  await page.keyboard.up('KeyA');
  await page.keyboard.up('Alt');
});

test('AC-K2.1 in the page: Space, Enter, Tab and WRITE armed', async ({ page }) => {
  await start(page);
  // a play key while WRITE is armed: WRITE stays armed
  await control(page, 'write').click();
  await expect.poll(async () => (await view(page)).writeArmed).toBe(true);
  await page.keyboard.down('KeyS');
  await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
  await page.keyboard.up('KeyS');
  await page.waitForTimeout(100);
  expect((await view(page)).writeArmed).toBe(true);
  await control(page, 'write').click();
  await expect.poll(async () => (await view(page)).writeArmed).toBe(false);
  // Space is the hold pedal while play is on; Enter activates the focused control
  await control(page, 'holdLower').focus();
  await page.keyboard.down('Space');
  await expect.poll(async () => (await view(page)).pedal).toBe(true);
  expect((await view(page)).perf.holdLower).toBe(0);  // Space did not press the button
  await page.keyboard.up('Space');
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await view(page)).perf.holdLower).toBe(1);
  // Tab moves the focus
  const before = await page.evaluate(() => document.activeElement?.getAttribute('data-control'));
  await page.keyboard.press('Tab');
  const after = await page.evaluate(() => document.activeElement?.getAttribute('data-control'));
  expect(after).not.toBe(before);
});
