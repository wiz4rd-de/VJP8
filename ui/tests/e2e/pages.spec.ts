// Page states (§5.7), the start card (F-1), the local web server (AC-B2), the bundle (AC-SC3).
import { expect, test } from '@playwright/test';
import fs from 'node:fs';
import path from 'node:path';
import { MIDI_MOCK, MIDI_REJECT, api, control, start } from './helpers';

const CARD = 'Click or press any key to start VJP8';

test('AC-SC2 before the gesture; without COOP/COEP; MIDI rejected', async ({ page, browser }) => {
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  for (let i = 0; i < 4; i++) await expect(page.locator(`[data-digit="${i}"]`)).toHaveAttribute('data-char', '');
  const ctx = await browser.newContext();
  const p2 = await ctx.newPage();
  await p2.goto(`http://localhost:${Number(process.env.VJP8_PW_PORT ?? 5173) + 1}/`);
  await expect(p2.getByRole('alert')).toHaveText(
    'VJP8 needs to be opened from http://localhost:5173 (cross-origin isolation is off).');
  await ctx.close();
  const ctx3 = await browser.newContext();
  const p3 = await ctx3.newPage();
  await p3.addInitScript(MIDI_REJECT);
  await start(p3);
  await control(p3, 'settings').click();
  await expect(p3.getByText('MIDI not available — use the computer keyboard.')).toBeVisible();
  await ctx3.close();
});

test('AC-F1.1 web: the start card shows first, and its dismissing click activates nothing', async ({ browser }) => {
  // WRITE acts on pointerdown; BANK and SETTINGS act on click: the whole click is swallowed
  for (const id of ['write', 'bank', 'settings']) {
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    await page.goto('/');
    await expect(page.getByText(CARD)).toBeVisible();
    const box = (await control(page, id).boundingBox())!;
    await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
    await expect(page.getByText(CARD)).toBeHidden();
    await page.waitForTimeout(300);
    await expect(page.getByRole('dialog'), id).toHaveCount(0);
    expect((await api(page).view()).writeArmed, id).toBe(false);
    expect(await page.evaluate(() => document.activeElement?.getAttribute('data-control') ?? null), id).toBe(null);
    // the next click acts as usual
    await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
    if (id === 'write') await expect.poll(async () => (await api(page).view()).writeArmed).toBe(true);
    else await expect(page.getByRole('dialog')).toHaveCount(1);
    await ctx.close();
  }
});

test('AC-F1.1 web: the dismissing key activates nothing', async ({ browser }) => {
  // a note key plays nothing; M does not toggle play; Alt+B opens nothing; Enter on nothing
  for (const key of ['KeyA', 'KeyM', 'Alt+KeyB', 'Space']) {
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    await page.goto('/');
    await expect(page.getByText(CARD)).toBeVisible();
    await page.keyboard.press(key);
    await expect(page.getByText(CARD)).toBeHidden();
    await page.waitForTimeout(400);
    expect(await page.evaluate(() => (window as any).__vjp8Test.rmsDb()), key).toBeLessThan(-90);
    const v = await api(page).view();
    expect(v.settings.keyboardPlay, key).toBe(1);
    expect(v.pedal, key).toBe(false);
    await expect(page.getByRole('dialog'), key).toHaveCount(0);
    // the next key acts as usual
    await page.keyboard.press('KeyM');
    await expect.poll(async () => (await api(page).view()).settings.keyboardPlay, { message: key }).toBe(0);
    await ctx.close();
  }
});

// F-1 step 3 and R-S3: the state is loaded before the card shows, so the panel behind it shows the saved
// positions; the display is blank and the LEDs are off until the gesture (§5.7); audio starts on it.
test('F-1 web: the saved state behind the card; audio on the first gesture', async ({ page }) => {
  await start(page);
  await control(page, 'keySplit').click();
  await control(page, 'vcfRes').focus();
  await page.keyboard.press('Shift+ArrowUp');
  await expect.poll(async () => (await api(page).view()).upper.b[11]).toBe(10);
  await page.evaluate(() => (window as any).__vjp8Test.save());
  const shown = () => page.evaluate(() => ({
    res: document.querySelector('[data-control="vcfRes"]')!.getAttribute('aria-valuenow'),
    cutoff: document.querySelector('[data-control="vcfFreq"]')!.getAttribute('aria-valuenow'),
    digits: [0, 1, 2, 3].map((i) => document.querySelector(`[data-digit="${i}"]`)!.getAttribute('data-char') ?? ''),
    lit: document.querySelectorAll('.led.on, .lfo-leds i.on, .text-led i.on').length,
  }));
  const before = await shown();
  expect(before.lit).toBeGreaterThan(0);
  await page.reload();
  await expect(page.getByText(CARD)).toBeVisible();
  // behind the card: the saved positions, a blank display, no LED, no audio callback yet
  await expect.poll(async () => (await shown()).res).toBe('10');
  const behind = await shown();
  expect(behind.cutoff).toBe(before.cutoff);
  expect(behind.digits).toEqual(['', '', '', '']);
  expect(behind.lit).toBe(0);
  expect(await page.evaluate(() => (window as any).__vjp8Test.audioBlocks())).toBe(0);
  expect((await api(page).view()).perf.keyMode).toBe(1);
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await expect.poll(() => page.evaluate(() => (window as any).__vjp8Test.audioBlocks())).toBeGreaterThan(0);
  await expect.poll(async () => (await shown()).lit).toBeGreaterThan(0);
  expect((await shown()).digits.join('')).not.toBe('');
});

test('AC-B2 the local web server, audio from a key and from Web MIDI', async ({ page, browserName }) => {
  const res = await page.request.get('/');
  expect(res.headers()['cross-origin-opener-policy']).toBe('same-origin');
  expect(res.headers()['cross-origin-embedder-policy']).toBe('require-corp');
  if (browserName === 'chromium') await page.addInitScript(MIDI_MOCK);
  await start(page);
  await page.keyboard.down('KeyA');
  await expect.poll(() => api(page).rms(), { timeout: 3000 }).toBeGreaterThan(-60);
  await page.keyboard.up('KeyA');
  await expect.poll(() => api(page).rms(), { timeout: 5000 }).toBeLessThan(-90);
  if (browserName === 'chromium') {
    await page.evaluate(() => (window as any).__midiMock.inject([0x90, 64, 100]));
    await expect.poll(() => api(page).rms(), { timeout: 3000 }).toBeGreaterThan(-60);
    await page.evaluate(() => (window as any).__midiMock.inject([0x80, 64, 0]));
    // VJP8 never sends MIDI (AC-M2.1)
    expect(await page.evaluate(() => (window as any).__midiMock.sent.length)).toBe(0);
  }
});

test('AC-SC3 the bundle has no raster images', async () => {
  const dist = path.resolve(process.cwd(), 'dist');  // run from ui/
  expect(fs.existsSync(dist), 'build ui/dist first (npm run build)').toBe(true);
  const files: string[] = [];
  const walk = (d: string) => {
    for (const e of fs.readdirSync(d, { withFileTypes: true })) {
      const p = path.join(d, e.name);
      if (e.isDirectory()) walk(p);
      else files.push(p);
    }
  };
  walk(dist);
  expect(files.length).toBeGreaterThan(3);
  for (const f of files) {
    expect(/\.(png|jpe?g|gif|webp|bmp)$/i.test(f), f).toBe(false);
    if (/\.(js|css|html|svg)$/.test(f)) expect(fs.readFileSync(f, 'utf8').includes('data:image/'), f).toBe(false);
  }
});
