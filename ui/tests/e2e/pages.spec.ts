// Page states (§5.7), the start card (F-1), the local web server (AC-B2), the bundle (AC-SC3).
import { expect, test, type Page } from '@playwright/test';
import fs from 'node:fs';
import path from 'node:path';
import { MIDI_MOCK, MIDI_REJECT, api, control, start } from './helpers';

const CARD = 'Click or press any key to start VSX-8';

test('AC-SC2 before the gesture; without COOP/COEP; MIDI rejected', async ({ page, browser }) => {
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  for (let i = 0; i < 4; i++) await expect(page.locator(`[data-digit="${i}"]`)).toHaveAttribute('data-char', '');
  const ctx = await browser.newContext();
  const p2 = await ctx.newPage();
  await p2.goto(`http://localhost:${Number(process.env.VSX8_PW_PORT ?? 5173) + 1}/`);
  await expect(p2.getByRole('alert')).toHaveText(
    'VSX-8 needs to be opened from http://localhost:5173 (cross-origin isolation is off).');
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
    expect(await page.evaluate(() => (window as any).__vsx8Test.rmsDb()), key).toBeLessThan(-90);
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
  await control(page, 'vcfFreq').focus();
  await page.keyboard.press('Shift+ArrowDown');
  await expect.poll(async () => (await api(page).view()).upper.b[10]).toBe(245);
  await page.evaluate(() => (window as any).__vsx8Test.save());
  const shown = () => page.evaluate(() => ({
    res: document.querySelector('[data-control="vcfRes"]')!.getAttribute('aria-valuenow'),
    cutoff: document.querySelector('[data-control="vcfFreq"]')!.getAttribute('aria-valuenow'),
    digits: [0, 1, 2, 3].map((i) => document.querySelector(`[data-digit="${i}"]`)!.getAttribute('data-char') ?? ''),
    lit: document.querySelectorAll('.led.on, .lfo-leds i.on, .text-led i.on').length,
  }));
  const before = await shown();
  expect(before.lit).toBeGreaterThan(0);
  // R-S3: every value the panel ever shows after the reload is recorded, from the first DOM change on
  await page.addInitScript(() => {
    const seen: string[] = [];
    (window as any).__seen = seen;
    new MutationObserver(() => {
      const res = document.querySelector('[data-control="vcfRes"]')?.getAttribute('aria-valuenow');
      const cut = document.querySelector('[data-control="vcfFreq"]')?.getAttribute('aria-valuenow');
      if (res == null || cut == null) return;
      const v = `${res}/${cut}`;
      if (seen.at(-1) !== v) seen.push(v);
    }).observe(document, { subtree: true, childList: true, attributes: true });
  });
  await page.reload();
  await expect(page.getByText(CARD)).toBeVisible();
  // behind the card: the saved positions from the first value shown on, a blank display, no LED, no audio
  await expect.poll(async () => (await shown()).res).toBe('10');
  expect(await page.evaluate(() => (window as any).__seen)).toEqual(['10/245']);
  const behind = await shown();
  expect(behind.cutoff).toBe(before.cutoff);
  expect(behind.digits).toEqual(['', '', '', '']);
  expect(behind.lit).toBe(0);
  expect(await page.evaluate(() => (window as any).__vsx8Test.audioBlocks())).toBe(0);
  expect((await api(page).view()).perf.keyMode).toBe(1);
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await expect.poll(() => page.evaluate(() => (window as any).__vsx8Test.audioBlocks())).toBeGreaterThan(0);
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
    // VSX-8 never sends MIDI (AC-M2.1)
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

// Writes a corrupt state from another page of the same origin, with no VSX-8 page running to overwrite it.
async function corruptState(page: Page) {
  await page.goto('/vsx8.js');
  await page.evaluate(() => new Promise<void>((resolve, reject) => {
    const req = indexedDB.open('vsx8', 1);
    req.onupgradeneeded = () => req.result.createObjectStore('state');
    req.onsuccess = () => {
      const tx = req.result.transaction('state', 'readwrite');
      tx.objectStore('state').put(new Uint8Array([86, 74, 80, 56, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12]), 'current');
      tx.oncomplete = () => { req.result.close(); resolve(); };
      tx.onerror = () => reject(tx.error);
    };
    req.onerror = () => reject(req.error);
  }));
}
const digits = (page: Page) => page.evaluate(() =>
  [0, 1, 2, 3].map((i) => document.querySelector(`[data-digit="${i}"]`)!.getAttribute('data-char') || '_').join(''));
// After the gesture: rE appears and stays for about 2 s from when the panel lights, then the slot shows.
async function expectReset(page: Page, lightTimeout = 500) {
  await expect.poll(() => digits(page), { timeout: lightTimeout }).toBe('__rE');
  await page.waitForTimeout(1300);
  expect(await digits(page)).toBe('__rE');
  await expect.poll(() => digits(page), { timeout: 2000 }).toBe('__11');  // first-run state, slot 11
}

// §8, §5.4: a corrupt saved state is reset with rE; its 2 s start when the panel lights, so a user who
// clicks the card late still sees it (D-032).
test('§8 web: a reset state shows rE for 2 s after a late gesture', async ({ page }) => {
  await corruptState(page);
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  await page.waitForTimeout(2600);
  expect(await digits(page)).toBe('____');  // blank behind the card
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await expectReset(page);
});

// Nothing is saved before the gesture, so leaving or reloading behind the card keeps the stored state
// and the reset is still shown on the next start (D-032).
test('§8 web: a reload behind the card keeps the corrupt state; the next start shows rE', async ({ page }) => {
  await corruptState(page);
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  await expect.poll(() => page.evaluate(() => !!(window as any).__vsx8Test?.view())).toBe(true);
  await page.waitForTimeout(1300);  // past the 1 s save timer
  await page.reload();               // visibilitychange, pagehide and beforeunload, no gesture
  await expect(page.getByText(CARD)).toBeVisible();
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await expectReset(page);
});

// The core's time starts when the panel lights, also when the audio context never starts (D-032).
test('§8 web: with a hanging audio context start, rE still shows for 2 s once the panel lights', async ({ page }) => {
  await corruptState(page);
  await page.addInitScript(() => {
    AudioContext.prototype.resume = () => new Promise<void>(() => {});  // never settles
  });
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await expect(page.getByText('No audio output available.')).toBeVisible({ timeout: 4000 });  // ~2 s wait
  await expectReset(page, 1000);
});

// Behind the card no control moves and no file loads (D-032).
test('F-1 web: wheel and file drops do nothing behind the card', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByText(CARD)).toBeVisible();
  await expect.poll(() => page.evaluate(() => !!(window as any).__vsx8Test?.view())).toBe(true);
  const v0 = await api(page).view();
  for (const id of ['vcfFreq', 'vcfSlope', 'vco1Range']) {
    const b = (await control(page, id).boundingBox())!;
    await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
    await page.mouse.wheel(0, 100);
    await page.mouse.wheel(0, -100);
    await page.mouse.wheel(0, 100);
  }
  await page.evaluate(() => {
    const dt = new DataTransfer();
    dt.items.add(new File(['x'], 'x.vsx8', { type: 'application/json' }));
    window.dispatchEvent(new DragEvent('dragover', { dataTransfer: dt, bubbles: true, cancelable: true }));
    window.dispatchEvent(new DragEvent('drop', { dataTransfer: dt, bubbles: true, cancelable: true }));
  });
  await page.waitForTimeout(300);
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toHaveCount(0);
  await page.mouse.click(3, 3);
  await expect(page.getByText(CARD)).toBeHidden();
  await page.waitForTimeout(300);
  const v1 = await api(page).view();
  expect(v1.upper.b).toEqual(v0.upper.b);
  expect(v1.upper.w).toEqual(v0.upper.w);
  expect(v1.upper.edited).toBe(false);
  await expect(page.getByRole('dialog', { name: 'Bank manager' })).toHaveCount(0);
  // after the gesture the wheel works
  const b = (await control(page, 'vcfFreq').boundingBox())!;
  await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
  await page.mouse.wheel(0, 100);
  await expect.poll(async () => (await api(page).view()).upper.b[10]).toBe(v0.upper.b[10] - 1);
});
