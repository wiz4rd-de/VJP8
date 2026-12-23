// Learn mode on the panel (R-U5): AC-U5.1 learning by mouse and by keyboard, AC-U5.2 no panel action.
import { expect, test, type Page } from '@playwright/test';
import { SECTIONS, type Control } from '../../src/layout';
import { controlKey } from '../../src/midi/controls';
import { MIDI_MOCK, MIDI_REJECT, api, control, dropFiles, enterLearn, midiWindow, start } from './helpers';

const view = (page: Page) => api(page).view();
const status = (page: Page) => page.locator('[data-learn-status]');
const badge = (page: Page, id: string) => page.locator(`[data-badge="${id}"]`);
const armed = async (page: Page) => (await view(page)).midiLearn.armed as string;
const cc = (page: Page, n: number, v: number) => page.evaluate((b) => (window as any).__midiMock.inject(b), [0xb0, n, v]);
const tab = (browserName: string) => (browserName === 'webkit' ? 'Alt+Tab' : 'Tab');

async function learnMode(page: Page, mock = MIDI_MOCK) {
  await page.addInitScript(mock);
  await start(page);
  await enterLearn(page);
}
// Esc with nothing armed: learn mode ends and the MIDI window is back; another Esc closes it.
async function leaveByEsc(page: Page) {
  await page.keyboard.press('Escape');
  await expect(page.locator('[data-badge]')).toHaveCount(0);
  await expect(midiWindow(page)).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(midiWindow(page)).toHaveCount(0);
}
// Learn mode by keyboard alone: the MIDI button, then Learn, which has the focus.
async function enterByKey(page: Page) {
  await control(page, 'midi').focus();
  await page.keyboard.press('Enter');
  await expect(midiWindow(page).getByRole('button', { name: 'Learn' })).toBeFocused();
  await page.keyboard.press('Enter');
  await expect(page.locator('[data-badge]')).toHaveCount(95);
  await expect(control(page, 'midi')).toBeFocused();
}
async function arm(page: Page, id: string) {
  await control(page, id).click();
  await expect.poll(() => armed(page), { message: id }).toBe(controlKey(id));
}
async function centre(page: Page, id: string) {
  const b = (await control(page, id).boundingBox())!;
  return { x: b.x + b.width / 2, y: b.y + b.height / 2 };
}
// Everything that a gesture could change. The LEDs are left out: the LFO LEDs follow the running LFOs.
async function sound(page: Page) {
  const { leds: _l, midiLearn: _m, ...rest } = await view(page);
  return rest;
}

test('AC-U5.1 CC 74 learned by mouse onto a slider, a rotary and a button, and acting', async ({ page }) => {
  await learnMode(page);
  await expect(status(page)).toHaveText('Choose a control.');
  await expect(badge(page, 'vcfFreq')).toHaveText('74');  // VSX-8 classic
  await expect(badge(page, 'bendVco')).toHaveText('–');

  // a slider: the CC moves away from VCF CUTOFF FREQ
  const bend = (await control(page, 'bendVco').getAttribute('aria-valuenow'))!;
  expect(bend).not.toBe('20');
  await arm(page, 'bendVco');
  await expect(badge(page, 'bendVco')).toHaveClass(/armed/);
  await expect(badge(page, 'bendVco')).toHaveCSS('animation-duration', '0.8s');  // 400 ms on, 400 ms off
  await expect(status(page)).toHaveText('BEND VCO: move a control on your MIDI device.');
  await cc(page, 74, 10);
  await expect(badge(page, 'bendVco')).toHaveText('74');
  await expect(badge(page, 'bendVco')).not.toHaveClass(/armed/);
  await expect(badge(page, 'vcfFreq')).toHaveText('–');
  await expect(status(page)).toHaveText('BEND VCO learned CC 74. VCF CUTOFF FREQ lost it.');
  await expect(control(page, 'bendVco')).toHaveAttribute('aria-valuenow', bend);  // the learned message does not act
  await cc(page, 74, 127);
  await expect(control(page, 'bendVco')).toHaveAttribute('aria-valuenow', '255');

  // a rotary, by a click on one of its positions; a first value of 127 selects Step
  const pos = (await page.locator('[data-control="lfoWave"] .pos').nth(3).boundingBox())!;
  await page.mouse.click(pos.x + pos.width / 2, pos.y + pos.height / 2);
  await expect.poll(() => armed(page)).toBe('lfo_wave');
  const wave = Number(await control(page, 'lfoWave').getAttribute('aria-valuenow'));
  await cc(page, 74, 127);
  await expect(badge(page, 'lfoWave')).toHaveText('74');
  await expect(status(page)).toHaveText('LFO WAVE FORM learned CC 74 (Step). BEND VCO lost it.');
  await expect(control(page, 'lfoWave')).toHaveAttribute('aria-valuenow', String(wave));
  await cc(page, 74, 0);
  await cc(page, 74, 127);
  await expect(control(page, 'lfoWave')).toHaveAttribute('aria-valuenow', String((wave + 1) % 4));

  // a button
  await arm(page, 'keyDual');
  await cc(page, 74, 127);
  await expect(badge(page, 'keyDual')).toHaveText('74');
  expect((await view(page)).perf.keyMode).toBe(2);  // the learned message does not press it
  await cc(page, 74, 0);
  await cc(page, 74, 127);
  await expect.poll(async () => (await view(page)).perf.keyMode).toBe(0);
});

test('AC-U5.1 learning and clearing with the keyboard only', async ({ page, browserName }) => {
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  await enterByKey(page);
  await control(page, 'mix').focus();
  await page.keyboard.press(tab(browserName));  // Tab still moves the focus: SOURCE MIX, then HPF CUTOFF FREQ
  await expect(control(page, 'hpf')).toBeFocused();
  await page.keyboard.press('Enter');
  await expect.poll(() => armed(page)).toBe('hpf');
  await cc(page, 85, 3);
  await expect(badge(page, 'hpf')).toHaveText('85');
  await expect(status(page)).toHaveText('HPF CUTOFF FREQ learned CC 85.');  // nobody lost it
  await cc(page, 85, 127);
  await expect(control(page, 'hpf')).toHaveAttribute('aria-valuenow', '255');
  // the same CC again is news again
  await page.keyboard.press('Enter');
  await expect(status(page)).toContainText('move a control');
  await cc(page, 85, 3);
  await expect(status(page)).toHaveText('HPF CUTOFF FREQ learned CC 85.');
  // Delete and Backspace clear the focused control
  await page.keyboard.press('Delete');
  await expect(badge(page, 'hpf')).toHaveText('–');
  await expect(status(page)).toHaveText('HPF CUTOFF FREQ has no CC.');
  await control(page, 'vcfRes').focus();
  await page.keyboard.press('Backspace');
  await expect(badge(page, 'vcfRes')).toHaveText('–');
  // off and on again: the earlier result is not shown as new
  await control(page, 'midi').focus();
  await page.keyboard.press('Enter');
  await expect(page.locator('[data-badge]')).toHaveCount(0);
  await expect(status(page)).toHaveText('');
  await expect(midiWindow(page).getByRole('button', { name: 'Learn' })).toBeFocused();
  await page.keyboard.press('Enter');
  await expect(status(page)).toHaveText('Choose a control.');
});

const groups: [string, (c: Control) => boolean][] = [
  ['sliders and knobs', (c) => c.kind === 'slider' || c.kind === 'knob'],
  ['switches, rotaries, the pad and the lever', (c) => ['switch', 'rotary', 'pad', 'lever'].includes(c.kind)],
  ['buttons', (c) => c.kind === 'button' && c.id !== 'midi'],
];
for (const [name, pick] of groups) {
  test(`AC-U5.2 mouse gestures only arm: ${name}`, async ({ page }) => {
    await learnMode(page);
    const before = await sound(page);
    for (const c of SECTIONS.flatMap((s) => s.controls).filter(pick)) {
      const p = await centre(page, c.id);
      const last = await armed(page);
      await page.mouse.move(p.x, p.y - 4);
      await page.mouse.wheel(0, -100);
      await page.mouse.down();
      await page.mouse.move(p.x + 5, p.y + 4, { steps: 2 });
      await page.mouse.up();
      await expect.poll(() => armed(page), { message: c.id }).toBe(controlKey(c.id) || last);
    }
    await page.waitForTimeout(100);
    expect(await sound(page)).toEqual(before);
    await expect(page.getByRole('dialog')).toHaveCount(0);  // BANK, SETTINGS and TAPE MEMORY opened nothing
  });
}

test('AC-U5.2 the pad and the lever stay at rest while a gesture holds them', async ({ page }) => {
  await learnMode(page);
  const rest = async (what: string) => {
    await page.waitForTimeout(100);
    const v = await view(page);
    expect([v.pad, v.lever], what).toEqual([false, 0]);
  };
  for (const id of ['pad', 'lever']) {
    const p = await centre(page, id);
    await page.mouse.move(p.x, p.y);
    await page.mouse.down();
    await page.mouse.move(p.x + 30, p.y, { steps: 3 });
    await rest(`${id}, mouse`);
    await page.mouse.up();
    await control(page, id).focus();
    for (const k of ['Enter', 'ArrowRight']) {
      await page.keyboard.down(k);
      await rest(`${id}, ${k}`);
      await page.keyboard.up(k);
    }
  }
});

test('AC-U5.2 double-clicks, Shift+click and keys change nothing; notes still play', async ({ page }) => {
  await learnMode(page);
  const before = await sound(page);
  for (const id of ['vcfFreq', 'volume', 'keySplit', 'write']) await control(page, id).dblclick();
  await expect(page.locator('input.typed')).toHaveCount(0);
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  for (const id of ['vcfFreq', 'vco2Range', 'vcfSlope', 'lfoWave', 'lever', 'pad', 'manual', 'bank']) {
    await control(page, id).focus();
    for (const k of ['ArrowUp', 'ArrowDown', 'ArrowRight', 'Home', 'End', 'Shift+ArrowUp', 'Shift+Enter', 'Enter']) await page.keyboard.press(k);
    if (controlKey(id)) await expect.poll(() => armed(page), { message: id }).toBe(controlKey(id));
  }
  for (const k of ['KeyB', 'Comma', 'KeyM', 'KeyW', 'Digit3']) await page.keyboard.press(`Alt+${k}`);
  await page.waitForTimeout(100);
  expect(await sound(page)).toEqual(before);
  await expect(page.getByRole('dialog')).toHaveCount(0);
  // the computer keyboard and MIDI play, with a control armed and focused
  await control(page, 'holdLower').focus();
  await page.keyboard.down('Space');
  await expect.poll(async () => (await view(page)).pedal).toBe(true);
  await page.keyboard.up('Space');
  await expect.poll(async () => (await view(page)).pedal).toBe(false);
  await page.keyboard.down('KeyS');
  await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
  await page.keyboard.up('KeyS');
  await expect.poll(() => api(page).rms()).toBeLessThan(-80);
  await page.evaluate(() => (window as any).__midiMock.inject([0x90, 60, 100]));
  await expect.poll(() => api(page).rms()).toBeGreaterThan(-60);
  await page.evaluate(() => (window as any).__midiMock.inject([0x80, 60, 0]));
  expect(await armed(page)).toBe('btn_manual');
});

test('AC-U5.2 with keyboard play off, Space arms a control and does not press it', async ({ page }) => {
  await learnMode(page);
  await page.keyboard.press('KeyM');
  await expect.poll(async () => (await view(page)).settings.keyboardPlay).toBe(0);
  for (const id of ['holdLower', 'bank', 'pad']) {
    await control(page, id).focus();
    await page.keyboard.press('Space');
  }
  await expect.poll(() => armed(page)).toBe('pad');
  const v = await view(page);
  expect([v.perf.holdLower, v.pad]).toEqual([0, false]);
  await expect(page.getByRole('dialog')).toHaveCount(0);
});

test('AC-U5.2 Esc in two stages; the MIDI button leaves; a state load ends the learn', async ({ page }) => {
  await learnMode(page);
  await arm(page, 'mix');
  await expect(status(page)).toContainText('SOURCE MIX');
  await page.keyboard.press('Escape');
  await expect.poll(() => armed(page)).toBe('');
  await expect(status(page)).toHaveText('Choose a control.');
  await expect(page.locator('[data-badge]')).toHaveCount(95);
  await leaveByEsc(page);
  // the controls work again
  await control(page, 'holdLower').click();
  await expect.poll(async () => (await view(page)).perf.holdLower).toBe(1);
  // the MIDI button leaves with a control armed, and the core stops waiting
  await enterLearn(page);
  await arm(page, 'mix');
  await control(page, 'midi').click();
  await expect(page.locator('[data-badge]')).toHaveCount(0);
  await expect(midiWindow(page)).toBeVisible();
  await expect.poll(() => armed(page)).toBe('');
  // the panel follows the core when a loaded map ends the learn (R-M4)
  await midiWindow(page).getByRole('button', { name: 'Learn' }).click();
  await arm(page, 'mix');
  await page.evaluate(() => (window as any).__vsx8Test.midiPresets.load('VSX-8 classic'));
  await expect(status(page)).toHaveText('Choose a control.');
  await expect(badge(page, 'mix')).not.toHaveClass(/armed/);
});

test('AC-U5.2 a drag, a held key and a typed entry in progress end when learn mode starts', async ({ page }) => {
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  const midiKey = () => enterByKey(page);
  // a slider dragged with the mouse while MIDI is pressed from the keyboard
  const p = await centre(page, 'vcfRes');
  await page.mouse.move(p.x, p.y);
  await page.mouse.down();
  await page.mouse.move(p.x, p.y - 20, { steps: 4 });
  await expect.poll(async () => (await view(page)).upper.b[11]).toBe(20);
  await midiKey();
  await page.mouse.move(p.x, p.y - 60, { steps: 4 });
  await page.mouse.up();  // the click that ends the old drag arms nothing
  await page.waitForTimeout(100);
  expect((await view(page)).upper.b[11]).toBe(20);
  expect(await armed(page)).toBe('');
  await leaveByEsc(page);
  // the same after a press in learn mode that was let go beside the control
  await midiKey();
  await page.mouse.move(p.x, p.y);
  await page.mouse.down();
  await page.mouse.move(1000, 600, { steps: 3 });  // the empty part of row 3
  await page.mouse.up();
  await page.waitForTimeout(100);
  expect(await armed(page)).toBe('');
  await leaveByEsc(page);
  await page.mouse.move(p.x, p.y);
  await page.mouse.down();
  await page.mouse.move(p.x, p.y - 20, { steps: 4 });
  await midiKey();
  await page.mouse.up();
  await page.waitForTimeout(100);
  expect(await armed(page)).toBe('');
  await leaveByEsc(page);
  // the lever and the pad let go
  const l = await centre(page, 'lever');
  await page.mouse.move(l.x, l.y);
  await page.mouse.down();
  await page.mouse.move(l.x + 30, l.y);
  await expect.poll(async () => (await view(page)).lever).toBeCloseTo(0.5, 2);
  await midiKey();
  await expect.poll(async () => (await view(page)).lever).toBe(0);
  await page.mouse.up();
  await leaveByEsc(page);
  const d = await centre(page, 'pad');
  await page.mouse.move(d.x, d.y);
  await page.mouse.down();
  await expect.poll(async () => (await view(page)).pad).toBe(true);
  await midiKey();
  await expect.poll(async () => (await view(page)).pad).toBe(false);
  await page.mouse.up();
  await leaveByEsc(page);
  // a typed entry closes without a value
  await control(page, 'mix').dblclick();
  await expect(page.locator('input.typed')).toBeVisible();
  await midiKey();
  await expect(page.locator('input.typed')).toHaveCount(0);
});

test('AC-U5.2 without MIDI input the status line says so; a dropped file ends learn mode', async ({ page }) => {
  await learnMode(page, MIDI_REJECT);
  await expect(status(page)).toHaveText('MIDI not available — use the computer keyboard.');
  await control(page, 'vcfFreq').hover();
  await expect(page.getByRole('tooltip')).toHaveText('VCF CUTOFF FREQ: CC 74');
  await control(page, 'bank').hover();
  await expect(page.getByRole('tooltip')).toHaveText('BANK cannot be assigned');
  await dropFiles(page, [{ name: 'x.vsx8', text: 'x' }]);
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toBeVisible();
  await expect(midiWindow(page)).toHaveCount(0);
  await expect(page.locator('[data-badge]')).toHaveCount(0);
});
