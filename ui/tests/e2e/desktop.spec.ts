// The desktop editor's page (SPEC R-S3, §9.4 UI bridge) with a stand-in for the JUCE
// WebBrowserComponent backend (`window.__JUCE__`), so the bundle runs as it does in the plugin.
import { expect, test } from '@playwright/test';
import { start } from './helpers';

// The stand-in: records what the page sends, answers every message, and lets the test emit the
// native events (`vsx8View`, ...).
const juceStandIn = () => {
  const listeners: Record<string, ((p: unknown) => void)[]> = {};
  const w = window as any;
  w.__sent = [] as string[];
  w.__replies = {} as Record<string, unknown>;  // a test's replies by message type (default {})
  w.__emitNative = (id: string, payload: string) => (listeners[id] || []).forEach((f) => f(payload));
  // What the native side receives on Linux: JUCE's WebKitGTK backend turns the message's UTF-8
  // bytes into a String through `juce::var (const char*)`, i.e. as Latin-1 characters.
  const linuxTransport = (s: string) => String.fromCharCode(...new TextEncoder().encode(s));
  w.__JUCE__ = {
    initialisationData: { vsx8Standalone: [false] },
    backend: {
      emitEvent: (_id: string, payload: string) => {
        w.__sent.push(linuxTransport(payload));
        const m = JSON.parse(payload);
        const reply = w.__replies[m.msg?.t] ?? {};
        setTimeout(() => w.__emitNative('vsx8Reply', JSON.stringify({ id: m.id, reply })), 0);
      },
      addEventListener: (id: string, fn: (p: unknown) => void) => {
        (listeners[id] = listeners[id] || []).push(fn);
      },
    },
  };
};

test('R-S3 desktop: the panel shows values only from the first complete view', async ({ page }) => {
  // a complete view from the core (the web build runs the same encoder as the editor)
  await start(page);
  const view = await page.evaluate(() => (window as any).__vsx8Test.view());
  const half = view.perf.panelMode === 1 ? view.upper : view.lower;
  const full = JSON.stringify({ t: 'view', full: true, ...view });
  const changeOnly = JSON.stringify({ t: 'view', full: false, leds: view.leds });

  const errors: string[] = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  await page.addInitScript(juceStandIn);
  await page.goto('/');
  await expect.poll(() => page.evaluate(() => (window as any).__sent.map((s: string) => JSON.parse(s).msg.t))).toContain('connect');
  const sliders = page.locator('[role=slider]');
  await page.waitForTimeout(200);
  await expect(sliders).toHaveCount(0);  // no panel, and so no values, before a complete view
  // a change-only view first: ignored, without an error
  await page.evaluate((p) => (window as any).__emitNative('vsx8View', p), changeOnly);
  await page.waitForTimeout(200);
  await expect(sliders).toHaveCount(0);
  expect(errors).toEqual([]);
  // then the complete view: the panel shows its values
  await page.evaluate((p) => (window as any).__emitNative('vsx8View', p), full);
  await expect.poll(() => sliders.count()).toBeGreaterThan(0);
  const cutoff = page.locator('[role=slider][aria-label*="VCF CUTOFF" i]').first();
  await expect(cutoff).toHaveAttribute('aria-valuenow', String(half.b[10]));
  expect(half.b[10]).not.toBe(0);
  expect(errors).toEqual([]);
});

// Opens the desktop page with the stand-in and a complete view, so the panel is there.
async function desktopPage(page: import('@playwright/test').Page) {
  await start(page);
  const view = await page.evaluate(() => (window as any).__vsx8Test.view());
  await page.addInitScript(juceStandIn);
  await page.goto('/');
  await expect.poll(() => page.evaluate(() => (window as any).__sent.length)).toBeGreaterThan(0);
  await page.evaluate((p) => (window as any).__emitNative('vsx8View', p), JSON.stringify({ t: 'view', full: true, ...view }));
  await expect(page.locator('[data-control="bank"]')).toBeVisible();
  return view;
}

test('§5.5 desktop: a non-ASCII rename reaches the native side intact (Linux web view)', async ({ page }) => {
  await desktopPage(page);
  await page.locator('[data-control="bank"]').click();
  const bank = page.getByRole('dialog', { name: 'Bank manager' });
  await bank.locator('[data-name-cell="3"]').dblclick();
  await bank.locator('input.name-input').fill('ABCDEFGHIJéXYZ😀');
  await page.keyboard.press('Enter');
  const received = await page.evaluate(() =>
    ((window as any).__sent as string[]).map((s) => JSON.parse(s).msg).filter((m) => m.t === 'rename'),
  );
  expect(received).toHaveLength(1);
  expect(received[0]).toMatchObject({ slot: 3, name: 'ABCDEFGHIJéXYZ😀' });
  // the wire carries ASCII only
  const raw = await page.evaluate(() => ((window as any).__sent as string[]).find((s) => s.includes('rename'))!);
  expect(/^[\x00-\x7f]*$/.test(raw)).toBe(true);
});

test('§5.5 desktop: the export notice names the file chosen in the save dialog', async ({ page }) => {
  await desktopPage(page);
  await page.evaluate(() => {
    const r = (window as any).__replies;
    r.exportBank = { t: 'export', name: 'VSX-8 bank.vsx8bank', text: '{}' };
    r.saveExport = { ok: true, name: 'qa-bank.vsx8bank' };  // the user chose another name
  });
  await page.locator('[data-control="bank"]').click();
  const bank = page.getByRole('dialog', { name: 'Bank manager' });
  await bank.getByRole('button', { name: 'Export bank' }).click();
  await expect(bank.getByRole('status')).toHaveText('Exported qa-bank.vsx8bank');
  const sent = await page.evaluate(() => ((window as any).__sent as string[]).map((s) => JSON.parse(s).msg));
  expect(sent.find((m) => m.t === 'saveExport')).toMatchObject({ name: 'VSX-8 bank.vsx8bank', text: '{}' });
  expect(sent.some((m) => m.t === 'exportDone')).toBe(true);
  // a write error names the path; Cancel shows nothing
  await page.evaluate(() => ((window as any).__replies.saveExport = { error: '/nope/qa-bank.vsx8bank' }));
  await bank.getByRole('button', { name: 'Export bank' }).click();
  await expect(bank.getByRole('status')).toHaveText('Could not write /nope/qa-bank.vsx8bank');
});
