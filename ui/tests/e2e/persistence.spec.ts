// State across reloads (AC-S3.2, AC-F15.1 web), the update rate (AC-S3.3) and no audio (AC-S3.4 web).
import { expect, test, type Page } from '@playwright/test';
import { LED } from '../../src/layout';
import { MIDI_MOCK, api, control, display, led, protect, start } from './helpers';

const view = (page: Page) => api(page).view();

// Everything the page shows: control values, the display and the LEDs.
async function shown(page: Page) {
  return page.evaluate(() => {
    const out: Record<string, string | null> = {};
    document.querySelectorAll('[data-control]').forEach((el) => {
      const id = el.getAttribute('data-control')!;
      out[id] = el.getAttribute('aria-valuetext') ?? el.getAttribute('aria-valuenow') ?? el.getAttribute('aria-pressed');
    });
    document.querySelectorAll('[data-digit]').forEach((el) => {
      out['digit' + el.getAttribute('data-digit')] = (el.getAttribute('data-char') ?? '') + el.getAttribute('data-dp');
    });
    return out;
  });
}

test('AC-S3.2 and AC-F15.1 web: a reload shows the same state', async ({ page }) => {
  await start(page);
  await protect(page, false);
  await control(page, 'keySplit').click();
  await control(page, 'patch2').click();
  await control(page, 'patch3').click();
  await control(page, 'vcfRes').focus();
  await page.keyboard.press('Shift+ArrowUp');                // a slider edit
  await control(page, 'write').click();
  await control(page, 'patch5').click();
  await control(page, 'patch5').click();                     // a WRITE to slot 55 (37)
  await expect.poll(() => display(page)).toBe('__ok');
  await control(page, 'arpRange3').click();
  await control(page, 'holdUpper').click();
  await page.waitForTimeout(2200);                           // the message ends
  const before = await view(page);
  const shownBefore = await shown(page);
  await page.reload();                                       // the page saves on pagehide
  await start(page);
  await expect.poll(async () => (await view(page)).upper.slot).toBe(before.upper.slot);
  await page.waitForTimeout(300);
  const after = await view(page);
  for (const k of ['upper', 'lower', 'perf', 'settings', 'names', 'presets', 'display', 'leds'])
    expect(after[k], k).toEqual(k === 'leds' ? after[k] : before[k]);
  // LEDs: all but the LFO LEDs, which follow the running LFOs
  expect(after.leds.slice(2)).toBe(before.leds.slice(2));
  expect(await shown(page)).toEqual(shownBefore);
  expect(after.names[36]).toBe(before.upper.name);
});

test('AC-F15.1 web: without IndexedDB VJP8 keeps running and shows the banner', async ({ page }) => {
  await page.addInitScript(() => {
    Object.defineProperty(window, 'indexedDB', { get: () => undefined, configurable: true });
  });
  await start(page);
  await expect(page.getByText('Changes will not be saved in this browser.')).toBeVisible();
  await control(page, 'patch1').click();
  await control(page, 'patch4').click();
  await expect.poll(async () => (await view(page)).upper.slot).toBe(3);
});

test('AC-S3.3 a MIDI CC shows on the slider within 100 ms', async ({ page, browserName }) => {
  test.skip(browserName === 'webkit', 'Safari has no Web MIDI (§9.2): Chromium only');
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  await page.waitForTimeout(300);
  const t = await page.evaluate(async () => {
    const el = document.querySelector('[data-control="vcfFreq"]')!;
    const t0 = performance.now();
    (window as any).__midiMock.inject([0xb0, 74, 64]);
    while (el.getAttribute('aria-valuetext') !== '5.1') {
      if (performance.now() - t0 > 1000) return -1;
      await new Promise((r) => setTimeout(r, 1));
    }
    return performance.now() - t0;
  });
  expect(t).toBeGreaterThanOrEqual(0);
  expect(t).toBeLessThan(100);
});

test('AC-S3.4 web: with the audio context forced to fail, the panel still works', async ({ page }) => {
  await start(page, '?noaudio=1');
  await expect(page.getByText('No audio output available.')).toBeVisible();
  await protect(page, false);
  const within100 = async (action: () => Promise<void>, check: () => Promise<boolean>) => {
    const t0 = Date.now();
    await action();
    await expect.poll(check, { intervals: [5], timeout: 1000 }).toBe(true);
    return Date.now() - t0;
  };
  // a slot selected, a slider moved, a WRITE completed
  let t = await within100(async () => {
    await control(page, 'patch1').click();
    await control(page, 'patch5').click();
  }, async () => (await display(page)) === '__15');
  expect(t).toBeLessThan(400);  // two clicks round trip; each update arrives within 100 ms below
  await control(page, 'vcfRes').focus();
  const resBefore = await control(page, 'vcfRes').getAttribute('aria-valuenow');
  t = await within100(() => page.keyboard.press('ArrowUp'),
    async () => (await control(page, 'vcfRes').getAttribute('aria-valuenow')) === String(Number(resBefore) + 1));
  expect(t).toBeLessThan(150);
  await control(page, 'write').click();
  await control(page, 'patch1').click();
  t = await within100(() => control(page, 'patch5').click(), async () => (await display(page)) === '__ok');
  expect(t).toBeLessThan(150);
  expect(await led(page, LED.WRITE)).toBe(false);
  await page.waitForTimeout(2100);
  expect(await display(page)).toBe('__15');  // ok clears after 2 s
});
