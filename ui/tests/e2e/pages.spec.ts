// Page states (§5.7), the start card (F-1), the local web server (AC-B2), the bundle (AC-SC3).
import { expect, test } from '@playwright/test';
import fs from 'node:fs';
import path from 'node:path';
import { MIDI_MOCK, MIDI_REJECT, api, control, start } from './helpers';

test('AC-SC2 before the gesture; without COOP/COEP; MIDI rejected', async ({ page, browser }) => {
  await page.goto('/');
  await expect(page.getByText('Click or press any key to start VJP8')).toBeVisible();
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

test('AC-F1.1 web: the start card shows first, and its dismissing click activates nothing', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByText('Click or press any key to start VJP8')).toBeVisible();
  // click exactly on the WRITE button: it must not arm WRITE
  const box = (await control(page, 'write').boundingBox())!;
  await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  await expect(page.getByText('Click or press any key to start VJP8')).toBeHidden();
  await expect.poll(() => page.evaluate(() => !!(window as any).__vjp8Test?.view())).toBe(true);
  await page.waitForTimeout(200);
  expect((await api(page).view()).writeArmed).toBe(false);
  // a key as the first gesture plays nothing
  const ctx = await page.context().browser()!.newContext();
  const p2 = await ctx.newPage();
  await p2.goto('/');
  await expect(p2.getByText('Click or press any key to start VJP8')).toBeVisible();
  await p2.keyboard.press('KeyA');
  await expect.poll(() => p2.evaluate(() => !!(window as any).__vjp8Test?.view())).toBe(true);
  await p2.waitForTimeout(400);
  expect(await p2.evaluate(() => (window as any).__vjp8Test.rmsDb())).toBeLessThan(-90);
  await ctx.close();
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
