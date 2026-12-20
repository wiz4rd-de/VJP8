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
  await page.reload();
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

// The final save on pagehide / visibilitychange (F-15): an edit and a WRITE, reloaded at once, well
// inside the 1 s save timer, come back.
test('AC-F15.1 web: a slider edit and a WRITE, reloaded at once', async ({ page }) => {
  await start(page);
  await protect(page, false);
  await control(page, 'keySplit').click();
  await control(page, 'vcfRes').focus();
  await page.keyboard.press('Shift+ArrowUp');                // a slider edit
  await control(page, 'write').click();
  await control(page, 'patch6').click();
  await control(page, 'patch6').click();                     // a WRITE to slot 66 (45)
  await expect.poll(() => display(page)).toBe('__ok');
  const before = await view(page);
  expect(before.upper.b[11]).toBe(10);
  expect(before.upper.slot).toBe(45);
  await page.reload();                                       // no wait: only the final save can land it
  await expect(page.getByText('Click or press any key to start VSX-8')).toBeVisible();
  await expect.poll(async () => (await view(page)).upper.slot).toBe(45);  // loaded before the gesture
  const after = await view(page);
  for (const k of ['upper', 'lower', 'perf', 'settings', 'names', 'presets'] as const) expect(after[k], k).toEqual(before[k]);
});

test('AC-F15.1 web: without IndexedDB VSX-8 keeps running and shows the banner', async ({ page }) => {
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
  // Each update is timed inside the page: from the action's event until the DOM shows the display, the
  // slider value and the LEDs it should.
  type Want = { display?: string; res?: string; leds?: Record<string, boolean> };
  const timed = (sel: string, action: 'click' | 'key', want: Want) =>
    page.evaluate(async ({ sel, action, want }) => {
      const t0 = performance.now();
      const el = document.querySelector(sel) as HTMLElement;
      if (action === 'click') el.dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, button: 0 }));
      else el.dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowUp', bubbles: true }));
      const ok = () => {
        if (want.display !== undefined &&
          [0, 1, 2, 3].map((i) => document.querySelector(`[data-digit="${i}"]`)!.getAttribute('data-char') || '_').join('') !== want.display)
          return false;
        if (want.res !== undefined && document.querySelector('[data-control="vcfRes"]')!.getAttribute('aria-valuenow') !== want.res)
          return false;
        for (const [id, on] of Object.entries(want.leds ?? {}))
          if (document.querySelector(`[data-root="${id}"] .led`)!.classList.contains('on') !== on) return false;
        return true;
      };
      while (!ok()) {
        if (performance.now() - t0 > 2000) return -1;
        await new Promise((r) => setTimeout(r, 1));
      }
      return performance.now() - t0;
    }, { sel, action, want });
  const within100 = (t: number) => {
    expect(t).toBeGreaterThanOrEqual(0);
    expect(t).toBeLessThan(100);
  };
  // An LED that stays as given for 600 ms (longer than a WRITE blink period).
  const steady = (id: string, on: boolean) =>
    page.evaluate(async ({ id, on }) => {
      for (let i = 0; i < 30; i++) {
        if (document.querySelector(`[data-root="${id}"] .led`)!.classList.contains('on') !== on) return false;
        await new Promise((r) => setTimeout(r, 20));
      }
      return true;
    }, { id, on });
  // a slot selected: the first digit lights its LED; the second shows the slot and puts the LED out
  within100(await timed('[data-control="patch1"]', 'click', { display: '__1-', leds: { patch1: true } }));
  within100(await timed('[data-control="patch5"]', 'click', { display: '__15', leds: { patch1: false } }));
  // a slider moved
  const res = Number(await control(page, 'vcfRes').getAttribute('aria-valuenow'));
  within100(await timed('[data-control="vcfRes"]', 'key', { res: String(res + 1) }));
  // a hold button: its LED
  within100(await timed('[data-control="holdUpper"]', 'click', { leds: { holdUpper: true } }));
  // a WRITE completed: ok, and the WRITE and PATCH NUMBER LEDs stop blinking and stay off
  await control(page, 'write').click();
  await control(page, 'patch1').click();
  within100(await timed('[data-control="patch5"]', 'click', { display: '__ok', leds: { write: false, patch1: false } }));
  expect(await steady('write', false)).toBe(true);
  expect(await steady('patch1', false)).toBe(true);
  expect(await led(page, LED.WRITE)).toBe(false);
  await page.waitForTimeout(2100);
  expect(await display(page)).toBe('__15');  // ok clears after 2 s
});
