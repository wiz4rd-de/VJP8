// Controls: R-U1, R-U1a, R-P1, R-P4, R-P5, R-U4 through the real UI.
import { expect, test, type Page } from '@playwright/test';
import { BTN, SECTIONS, type Control } from '../../src/layout';
import { api, control, panelByte, start } from './helpers';

async function center(page: Page, id: string) {
  const box = (await control(page, id).boundingBox())!;
  return { x: box.x + box.width / 2, y: box.y + box.height / 2 };
}
async function setField(page: Page, f: number, v: number) {
  await api(page).send({ t: 'field', f, v });
  await expect.poll(() => panelByte(page, f)).toBe(v);
}
async function drag(page: Page, id: string, dx: number, dy: number, fine = false) {
  const c = await center(page, id);
  await page.mouse.move(c.x, c.y);
  if (fine) await page.keyboard.down('ControlOrMeta');
  await page.mouse.down();
  const steps = 10;
  for (let i = 1; i <= steps; i++) await page.mouse.move(c.x + (dx * i) / steps, c.y + (dy * i) / steps);
  await page.mouse.up();
  if (fine) await page.keyboard.up('ControlOrMeta');
}
// A real click at the centre of a switch or rotary position.
async function clickPosition(page: Page, id: string, i: number) {
  const b = (await page.locator(`[data-control="${id}"] .hit, [data-control="${id}"] .pos`).nth(i).boundingBox())!;
  await page.mouse.click(b.x + b.width / 2, b.y + b.height / 2);
}
const lever = async (page: Page) => (await api(page).view()).lever as number;

test.describe('AC-U1.1 sliders, knobs, switches and the lever', () => {
  // The same gestures on a slider (VCF CUTOFF FREQ) and on a plain knob (SOURCE MIX).
  for (const [id, f] of [['vcfFreq', 10], ['mix', 8]] as const) {
    test(`drag, fine drag, wheel, shift-wheel, typed entry on ${id}`, async ({ page }) => {
      await start(page);
      await setField(page, f, 100);
      await drag(page, id, 0, -20);
      await expect.poll(() => panelByte(page, f)).toBe(120);  // +20
      await drag(page, id, 0, -20, true);
      await expect.poll(() => panelByte(page, f)).toBe(125);  // +5
      const c = await center(page, id);
      await page.mouse.move(c.x, c.y);
      await page.mouse.wheel(0, -100);
      await expect.poll(() => panelByte(page, f)).toBe(126);  // +1
      await page.keyboard.down('Shift');
      await page.mouse.wheel(0, -100);
      await expect.poll(() => panelByte(page, f)).toBe(136);  // +10
      await page.mouse.wheel(-100, 0);  // Shift+wheel reported on the X axis
      await expect.poll(() => panelByte(page, f)).toBe(146);  // +10
      await page.keyboard.up('Shift');
      // typing 12 clamps to 255; typing abc reverts
      await control(page, id).dblclick();
      await page.keyboard.press('ControlOrMeta+a');
      await page.keyboard.type('12');
      await page.keyboard.press('Enter');
      await expect.poll(() => panelByte(page, f)).toBe(255);
      await control(page, id).dblclick();
      await page.keyboard.press('ControlOrMeta+a');
      await page.keyboard.type('abc');
      await page.keyboard.press('Enter');
      await page.waitForTimeout(100);
      expect(await panelByte(page, f)).toBe(255);
    });
  }

  test('VCO-2 RANGE typed 7 and dragged 10 px; FINE typed 10', async ({ page }) => {
    await start(page);
    await control(page, 'vco2Range').dblclick();
    await page.keyboard.press('ControlOrMeta+a');
    await page.keyboard.type('7');
    await page.keyboard.press('Enter');
    await expect.poll(() => panelByte(page, 6)).toBe(133);  // +7 semitones
    await drag(page, 'vco2Range', 0, -10);
    await expect.poll(() => panelByte(page, 6)).toBe(145);  // +2 positions: +9
    await control(page, 'vco2Fine').dblclick();
    await page.keyboard.press('ControlOrMeta+a');
    await page.keyboard.type('10');
    await page.keyboard.press('Enter');
    await expect.poll(() => panelByte(page, 7)).toBe(153);  // +9.8 cents
    expect((await api(page).view()).upper.v[7]).toBe('+9.8');
  });

  test('switch and rotary position clicks; lever drag and release outside; focused slider keys', async ({ page }) => {
    await start(page);
    // real mouse clicks: VCO-1 RANGE 2' and WAVEFORM SQUARE (the positions the review found covered),
    // the SLOPE switch's top position (every position of every switch and rotary: layout.spec.ts)
    await clickPosition(page, 'vco1Range', 3);
    await expect.poll(() => panelByte(page, 27)).toBe(3);
    await clickPosition(page, 'vco1Wave', 3);
    await expect.poll(() => panelByte(page, 28)).toBe(3);
    await clickPosition(page, 'vcfSlope', 1);
    await expect.poll(() => panelByte(page, 32)).toBe(1);  // -24 dB (bottom)
    await clickPosition(page, 'vcfSlope', 0);
    await expect.poll(() => panelByte(page, 32)).toBe(0);  // -12 dB (top)
    // lever: drag 30 px -> +0.5, then out of the window and released there -> 0
    const lv = await center(page, 'lever');
    await page.mouse.move(lv.x, lv.y);
    await page.mouse.down();
    await page.mouse.move(lv.x + 15, lv.y);
    await page.mouse.move(lv.x + 30, lv.y);
    await expect.poll(() => lever(page)).toBeCloseTo(0.5, 2);
    await page.mouse.move(lv.x + 30, -40);  // above the viewport
    await expect.poll(() => lever(page)).toBeCloseTo(0.5, 2);  // still held
    await page.mouse.up();
    await expect.poll(() => lever(page)).toBe(0);
    // a focused slider: Up, Shift+Up, End
    await setField(page, 11, 50);
    await control(page, 'vcfRes').focus();
    await page.keyboard.press('ArrowUp');
    await expect.poll(() => panelByte(page, 11)).toBe(51);
    await page.keyboard.press('Shift+ArrowUp');
    await expect.poll(() => panelByte(page, 11)).toBe(61);
    await page.keyboard.press('End');
    await expect.poll(() => panelByte(page, 11)).toBe(255);
  });

  test('the lever held by an arrow key springs back on blur of the lever and of the window', async ({ page }) => {
    await start(page);
    await control(page, 'lever').focus();
    await page.keyboard.down('ArrowRight');
    await expect.poll(() => lever(page)).toBe(1);
    await control(page, 'vcfRes').focus();  // the lever loses focus, the key still down
    await expect.poll(() => lever(page)).toBe(0);
    await page.keyboard.up('ArrowRight');
    await control(page, 'lever').focus();
    await page.keyboard.down('ArrowLeft');
    await expect.poll(() => lever(page)).toBe(-1);
    await page.evaluate(() => window.dispatchEvent(new Event('blur')));  // the window loses focus
    await expect.poll(() => lever(page)).toBe(0);
    await page.keyboard.up('ArrowLeft');
  });
});

function allControls(): Control[] {
  return SECTIONS.flatMap((s) => s.controls);
}

test('AC-P1.1 every control changes its field or setting; SPLIT panel LOWER; the disabled control', async ({ page }) => {
  await start(page);
  const v0 = await api(page).view();
  // sliders, knobs, switches and selectors: one keyboard step each
  for (const c of allControls()) {
    if (!c.binding || !['slider', 'knob', 'switch', 'rotary'].includes(c.kind)) continue;
    const b = c.binding;
    const read = async () => {
      const v = await api(page).view();
      if (b.k === 'byte') return v.upper.b[b.f];
      if (b.k === 'switch') return v.upper.w[b.f - 24];
      return v.perf[b.key];
    };
    const before = await read();
    await control(page, c.id).focus();
    const up = c.kind === 'switch' ? (before === (c.values ?? [])[0] ? 'ArrowDown' : 'ArrowUp')
      : c.kind === 'rotary' ? (before >= 3 ? 'ArrowDown' : 'ArrowUp')
      : before >= 255 ? 'ArrowDown' : 'ArrowUp';
    await page.keyboard.press(up);
    await expect.poll(read, { message: c.aria }).not.toBe(before);
  }
  // every button bound to a §4.3 setting: each press changes the setting to the button's value; in each
  // group the button whose value is already set goes last, so every press is a change
  const perf = async (key: string) => (await api(page).view()).perf[key] as number;
  const press = async (id: string, key: string, want: number) => {
    expect(await perf(key), `${id} before`).not.toBe(want);
    await control(page, id).click();
    await expect.poll(() => perf(key), { message: id }).toBe(want);
  };
  const group = async (key: string, entries: [string, number][]) => {
    const cur = await perf(key);
    for (const [id, want] of [...entries.filter((e) => e[1] !== cur), ...entries.filter((e) => e[1] === cur)]) {
      if (want === (await perf(key))) continue;  // the current value: nothing to change
      await press(id, key, want);
    }
  };
  await group('keyMode', [['keyDual', 0], ['keySplit', 1], ['keyWhole', 2]]);
  if ((await perf('keyMode')) === 2) await press('keySplit', 'keyMode', 1);  // PANEL MODE LOWER needs DUAL or SPLIT
  await group('panelMode', [['panelLower', 0], ['panelUpper', 1]]);
  await group('panelMode', [['panelUpper', 1], ['panelLower', 0]]);
  for (let i = 0; i < 4; i++) await press(`arpMode${i}`, 'arpMode', i + 1);  // UP, DOWN, U&D, RANDOM
  await press('arpMode3', 'arpMode', 0);  // the lit one: off
  await group('arpRange', [1, 2, 3, 4].map((r) => [`arpRange${r}`, r] as [string, number]));
  await group('arpRange', [4, 3, 2, 1].map((r) => [`arpRange${r}`, r] as [string, number]));
  await group('assign', [0, 1, 2, 3].map((m) => [`assign${m}`, m] as [string, number]));
  await group('assign', [3, 2, 1, 0].map((m) => [`assign${m}`, m] as [string, number]));
  for (const [id, key] of [['holdLower', 'holdLower'], ['holdUpper', 'holdUpper']]) {
    const b = await perf(key);
    await press(id, key, 1 - b);
    await press(id, key, b);
  }
  // every §4.3 setting button was pressed at least once
  const pressedIds = ['keyDual', 'keySplit', 'keyWhole', 'panelLower', 'panelUpper', 'holdLower', 'holdUpper',
    ...[0, 1, 2, 3].flatMap((i) => [`arpMode${i}`, `assign${i}`, `arpRange${i + 1}`])];
  const settingButtons = allControls().filter((c) => c.kind === 'button' && /^(KEY MODE|PANEL MODE|ARPEGGIO MODE|ARPEGGIO RANGE|ASSIGN MODE|HOLD) /.test(c.aria));
  expect(settingButtons.map((c) => c.id).sort()).toEqual([...pressedIds].sort());
  // the lever: dragged 30 px right, then released
  const lv = await center(page, 'lever');
  await page.mouse.move(lv.x, lv.y);
  await page.mouse.down();
  await page.mouse.move(lv.x + 30, lv.y, { steps: 3 });
  await expect.poll(async () => (await api(page).view()).lever).toBeCloseTo(0.5, 2);
  await page.mouse.up();
  await expect.poll(async () => (await api(page).view()).lever).toBe(0);
  // pad
  const pad = await center(page, 'pad');
  await page.mouse.move(pad.x, pad.y);
  await page.mouse.down();
  await expect.poll(async () => (await api(page).view()).pad).toBe(true);
  await page.mouse.up();
  await expect.poll(async () => (await api(page).view()).pad).toBe(false);
  await control(page, 'keySplit').click();
  // SPLIT with panel mode LOWER: the Lower buffer changes and the Upper does not
  await control(page, 'panelLower').click();
  await expect.poll(async () => (await api(page).view()).perf.panelMode).toBe(0);
  const before = await api(page).view();
  await control(page, 'vcfFreq').focus();
  await page.keyboard.press('ArrowDown');
  await expect.poll(async () => (await api(page).view()).lower.b[10]).toBe(before.lower.b[10] - 1);
  expect((await api(page).view()).upper.b[10]).toBe(before.upper.b[10]);
  // WHOLE: PANEL MODE LOWER shows its tooltip; clicking neither changes the panel mode nor cancels WRITE
  await control(page, 'keyWhole').click();
  await control(page, 'write').click();
  await control(page, 'panelLower').hover();
  await expect(page.getByRole('tooltip')).toHaveText('Not available in WHOLE');
  await expect(control(page, 'panelLower')).toHaveAttribute('aria-disabled', 'true');
  await control(page, 'panelLower').click({ force: true });  // a real click on the disabled control
  await page.waitForTimeout(100);
  const v = await api(page).view();
  expect(v.perf.panelMode).toBe(1);
  expect(v.writeArmed).toBe(true);
  void v0;
});

// The engine values themselves are checked against the engine's own control laws in the core test
// "AC-P4.1 core: every tooltip engine value equals the engine's" (native and WASM); here the panel and
// the tooltip must show exactly the core's strings for every slider and knob.
// One test per byte: together they come too close to the time limit on a slow machine.
for (const byte of [0, 128, 255]) {
  test(`AC-P4.1 tooltips equal the engine values for byte ${byte}`, async ({ page }) => {
    await start(page);
    const knobsAndSliders = allControls().filter((c) => (c.kind === 'slider' || c.kind === 'knob') && c.binding);
    for (const c of knobsAndSliders) {
      const b = c.binding!;
      if (b.k === 'byte') await api(page).send({ t: 'field', f: b.f, v: byte });
      else if (b.k === 'perf') await api(page).send({ t: 'perf', id: b.key, v: byte, panel: true });
    }
    await page.waitForTimeout(150);
    const v = await api(page).view();
    for (const c of knobsAndSliders) {
      const b = c.binding!;
      const t = b.k === 'byte' ? { v: v.upper.v[b.f], e: v.upper.e[b.f] } : v.perfText[(b as any).key];
      await control(page, c.id).hover();
      await expect(page.getByRole('tooltip'), c.aria).toHaveText(`${c.legend} ${t.v} = ${t.e}`);
      await expect(control(page, c.id)).toHaveAttribute('aria-valuetext', t.v);  // the panel shows the same value
    }
  });
}

test('AC-P4.1 the tooltip examples of R-P4', async ({ page }) => {
  await start(page);
  const hoverText = async (id: string) => {
    await control(page, id).hover();
    return page.getByRole('tooltip').textContent();
  };
  await api(page).send({ t: 'field', f: 10, v: 255 });
  await api(page).send({ t: 'field', f: 6, v: 85 });
  await api(page).send({ t: 'field', f: 15, v: 0 });
  await api(page).send({ t: 'perf', id: 'volume', v: 0, panel: true });
  await page.waitForTimeout(100);
  expect(await hoverText('vcfFreq')).toBe('CUTOFF FREQ 10.0 = 18400 Hz');
  expect(await hoverText('vco2Range')).toBe("RANGE 0 = 8'");
  expect(await hoverText('vcaLevel')).toBe('LEVEL 0.0 = -40.2 dB');
  expect(await hoverText('volume')).toBe('VOLUME 0.0 = -inf dB');
  for (const [b, want] of [[0, 'L 100 %'], [128, 'CENTER'], [191, 'U 50 %']] as const) {
    await api(page).send({ t: 'perf', id: 'balance', v: b, panel: true });
    await page.waitForTimeout(80);
    expect(await hoverText('balance')).toBe(`BALANCE ${want} = ${want}`);
  }
});

test('AC-U4.1 Shift+click on SPLIT and on DUAL', async ({ page }) => {
  await start(page);
  await control(page, 'keySplit').click({ modifiers: ['Shift'] });
  await expect.poll(async () => (await api(page).view()).splitLearn).toBe(true);
  await control(page, 'keyDual').click({ modifiers: ['Shift'] });
  await expect.poll(async () => (await api(page).view()).perf.keyMode).toBe(0);  // as a plain click
  expect((await api(page).view()).splitLearn).toBe(false);
});
