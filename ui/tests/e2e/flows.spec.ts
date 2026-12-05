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
// The LEDs are left out: the LFO LEDs change on their own and would end the wait early.
async function nudge(page: Page, id: string, key: 'ArrowUp' | 'ArrowDown' = 'ArrowDown') {
  const state = async () => JSON.stringify({ ...(await api(page).view()), leds: '' });
  const before = await state();
  await control(page, id).focus();
  await page.keyboard.press(key);
  await expect.poll(async () => (await state()) !== before).toBe(true);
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

// F-9 / §5.6: the split point typed in Settings. After Enter the field shows the value that was set
// (clamped), never the previous one, so leaving the field later commits nothing stale. Esc reverts
// a typed value and closes Settings (R-U1, R-U2; DECISIONS.md).
test('F-9 the split point typed in Settings: Enter, leaving the field and Esc', async ({ page }) => {
  await start(page);
  await page.keyboard.press('Alt+Comma');
  const settings = page.getByRole('dialog', { name: 'Settings' });
  const field = settings.locator('#split');
  const label = settings.locator('.split span');
  const typeSplit = async (text: string) => {
    await field.click();
    await page.keyboard.press('ControlOrMeta+a');
    await page.keyboard.type(text);
  };
  await typeSplit('20');
  await page.keyboard.press('Enter');
  await expect(label).toHaveText('C#2 (37)');  // out of range: clamped
  await expect(field).toHaveValue('37');
  await typeSplit('64');
  await page.keyboard.press('Enter');
  await expect(label).toHaveText('E4 (64)');
  await expect(field).toHaveValue('64');
  // a click outside closes Settings; the field's blur keeps 64
  await page.mouse.click(30, 30);
  await expect(settings).toBeHidden();
  await page.waitForTimeout(200);
  expect((await view(page)).perf.splitPoint).toBe(64);

  // leaving the field commits a typed value (here by Close)
  await page.keyboard.press('Alt+Comma');
  await expect(field).toHaveValue('64');
  await typeSplit('70');
  await settings.getByRole('button', { name: 'Close' }).click();
  await expect(settings).toBeHidden();
  await expect.poll(async () => (await view(page)).perf.splitPoint).toBe(70);

  // Esc in the field: the typed value is reverted and Settings closes
  await page.keyboard.press('Alt+Comma');
  await expect(field).toHaveValue('70');
  await typeSplit('50');
  await page.keyboard.press('Escape');
  await expect(settings).toBeHidden();
  await page.waitForTimeout(200);
  expect((await view(page)).perf.splitPoint).toBe(70);
  await page.keyboard.press('Alt+Comma');
  await expect(field).toHaveValue('70');
  // a non-number reverts
  await typeSplit('abc');
  await page.keyboard.press('Enter');
  await expect(field).toHaveValue('70');
  expect((await view(page)).perf.splitPoint).toBe(70);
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

test('AC-U2.1 every shortcut acts and sounds no note', async ({ page }) => {
  await start(page);
  const silent = async (what: string) => {
    await page.waitForTimeout(250);
    expect(await api(page).rms(), `${what}: no note`).toBeLessThan(-90);
    const v = await view(page);
    expect(v.lever, `${what}: no lever`).toBe(0);
    expect(v.pad, `${what}: no pad`).toBe(false);
  };
  // Each shortcut is held (Alt down, key down) while the silence is measured, then released.
  const shortcut = async (code: string, check: () => Promise<void>) => {
    await page.keyboard.down('Alt');
    await page.keyboard.down(code);
    await check();
    await silent(`Alt+${code}`);
    await page.keyboard.up(code);
    await page.keyboard.up('Alt');
  };
  await shortcut('KeyB', () => expect(page.getByRole('dialog', { name: 'Bank manager' })).toBeVisible());
  await page.keyboard.press('Escape');
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toBeHidden();
  await shortcut('Comma', () => expect(page.getByRole('dialog', { name: 'Settings' })).toBeVisible());
  await page.keyboard.press('Escape');
  await expect(page.getByRole('dialog', { name: 'Settings' })).toBeHidden();
  await shortcut('KeyM', () => expect.poll(async () => (await view(page)).upper.manual).toBe(true));
  // W is the C# key of the map (R-K1): with Alt it is WRITE only
  await shortcut('KeyW', () => expect.poll(async () => (await view(page)).writeArmed).toBe(true));
  await shortcut('KeyW', () => expect.poll(async () => (await view(page)).writeArmed).toBe(false));
  // Alt+1 … Alt+8: each is PATCH NUMBER d, as the first digit and again as the second
  for (let d = 1; d <= 8; d++) {
    await shortcut(`Digit${d}`, () => expect.poll(async () => (await view(page)).pending).toBe(d));
    await shortcut(`Digit${d}`, () => expect.poll(async () => (await view(page)).upper.slot).toBe((d - 1) * 9));
    expect((await view(page)).pending).toBe(0);
  }
});

test('R-U2 a shortcut held down acts once (auto-repeat ignored)', async ({ page }) => {
  await start(page);
  await protect(page, false);
  await slot(page, 1, 2);
  await expect.poll(async () => (await view(page)).upper.slot).toBe(1);
  const res = (await view(page)).upper.b[11];
  await control(page, 'vcfRes').focus();
  await page.keyboard.press('ArrowUp');
  await expect.poll(async () => (await view(page)).upper.b[11]).toBe(res + 1);  // EDITED
  expect((await view(page)).upper.edited).toBe(true);
  // Alt+W with auto-repeat: armed once, not armed and cancelled
  await page.keyboard.down('Alt');
  await page.keyboard.down('KeyW');
  await page.keyboard.down('KeyW');  // a repeat (Playwright sends repeat: true for a key already down)
  await page.keyboard.up('KeyW');
  await expect.poll(async () => (await view(page)).writeArmed).toBe(true);
  await page.keyboard.press('KeyW');  // Alt still held: a fresh press cancels
  await expect.poll(async () => (await view(page)).writeArmed).toBe(false);
  // Alt+3 with auto-repeat: a pending digit 3, not slot 33 replacing the EDITED buffer
  await page.keyboard.down('Digit3');
  await page.keyboard.down('Digit3');
  await page.keyboard.up('Digit3');
  await page.keyboard.up('Alt');
  await expect.poll(async () => (await view(page)).pending).toBe(3);
  const v = await view(page);
  expect(v.upper.slot).toBe(1);
  expect(v.upper.edited).toBe(true);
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

test('AC-K2.1 in the page: blur and text focus release every held key', async ({ page }) => {
  await start(page);
  expect((await view(page)).settings.keyboardPlay).toBe(1);  // the web build starts with play on (R-K2)
  const keys = ['KeyA', 'Space', 'Digit2', 'Digit3'];  // a note, the pedal, the lever right, the pad
  const holdAll = async () => {
    await control(page, 'holdLower').focus();
    for (const k of keys) await page.keyboard.down(k);
    await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
    await expect.poll(async () => { const v = await view(page); return [v.pedal, v.lever, v.pad]; }).toEqual([true, 1, true]);
  };
  const released = async (what: string) => {
    await expect.poll(async () => { const v = await view(page); return [v.pedal, v.lever, v.pad]; }, { message: what })
      .toEqual([false, 0, false]);
    await expect.poll(() => api(page).rms(), { timeout: 8000, message: what }).toBeLessThan(-90);
    for (const k of [...keys].reverse()) await page.keyboard.up(k);  // the late key-ups change nothing
    await page.waitForTimeout(100);
    const v = await view(page);
    expect([v.pedal, v.lever, v.pad], what).toEqual([false, 0, false]);
  };
  // window blur: focus moves into a child frame, so the browser blurs the page's window
  await holdAll();
  await page.evaluate(() => {
    const f = document.createElement('iframe');
    f.id = 'blur-probe';
    f.style.cssText = 'position:fixed;left:0;top:0;width:40px;height:40px;z-index:99';
    document.body.appendChild(f);
  });
  const blurred = page.evaluate(() => new Promise<boolean>((r) => addEventListener('blur', () => r(true), { once: true })));
  await page.locator('#blur-probe').contentFrame().locator('body').click();
  expect(await blurred).toBe(true);
  await released('blur');
  await page.evaluate(() => document.getElementById('blur-probe')!.remove());
  // a text field gaining focus: the typed entry of a slider (double-click)
  await holdAll();
  await control(page, 'vcfFreq').dblclick();
  await expect.poll(() => page.evaluate(() => document.activeElement?.tagName)).toBe('INPUT');
  await released('text focus');
  await page.keyboard.press('Escape');
});

// R-K2 / AC-K2.1: while play is on, Space is the hold pedal and Enter activates the focused control,
// overlay checkboxes included (DECISIONS.md).
test('AC-K2.1 in the page: Enter toggles a focused overlay checkbox while play is on', async ({ page }) => {
  await start(page);
  await page.keyboard.press('Alt+Comma');
  const omni = page.getByRole('dialog', { name: 'Settings' }).getByLabel('Omni');
  await omni.focus();
  const before = (await view(page)).perf.omni;
  await page.keyboard.down('Space');
  await expect.poll(async () => (await view(page)).pedal).toBe(true);  // Space: the pedal
  await page.keyboard.up('Space');
  await expect.poll(async () => (await view(page)).pedal).toBe(false);
  expect((await view(page)).perf.omni).toBe(before);
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await view(page)).perf.omni).toBe(1 - before);
  await expect(omni).toBeChecked({ checked: before === 0 });
  await page.keyboard.press('Escape');
  // the bank manager's Memory protect checkbox
  await page.keyboard.press('Alt+KeyB');
  const prot = page.getByRole('dialog', { name: 'Bank manager' }).getByLabel('Memory protect');
  await prot.focus();
  const p0 = (await view(page)).perf.memProtect;
  await page.keyboard.press('Enter');
  await expect.poll(async () => (await view(page)).perf.memProtect).toBe(1 - p0);
});
