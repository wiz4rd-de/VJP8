// The desktop editor's page (SPEC R-S3, §9.4 UI bridge) with a stand-in for the JUCE
// WebBrowserComponent backend (`window.__JUCE__`), so the bundle runs as it does in the plugin.
import { expect, test } from '@playwright/test';
import { start } from './helpers';

// The stand-in: records what the page sends, answers every message, and lets the test emit the
// native events (`vjp8View`, ...).
const juceStandIn = () => {
  const listeners: Record<string, ((p: unknown) => void)[]> = {};
  const w = window as any;
  w.__sent = [] as string[];
  w.__emitNative = (id: string, payload: string) => (listeners[id] || []).forEach((f) => f(payload));
  w.__JUCE__ = {
    initialisationData: { vjp8Standalone: [false] },
    backend: {
      emitEvent: (_id: string, payload: string) => {
        w.__sent.push(payload);
        const m = JSON.parse(payload);
        setTimeout(() => w.__emitNative('vjp8Reply', JSON.stringify({ id: m.id, reply: {} })), 0);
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
  const view = await page.evaluate(() => (window as any).__vjp8Test.view());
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
  await page.evaluate((p) => (window as any).__emitNative('vjp8View', p), changeOnly);
  await page.waitForTimeout(200);
  await expect(sliders).toHaveCount(0);
  expect(errors).toEqual([]);
  // then the complete view: the panel shows its values
  await page.evaluate((p) => (window as any).__emitNative('vjp8View', p), full);
  await expect.poll(() => sliders.count()).toBeGreaterThan(0);
  const cutoff = page.locator('[role=slider][aria-label*="VCF CUTOFF" i]').first();
  await expect(cutoff).toHaveAttribute('aria-valuenow', String(half.b[10]));
  expect(half.b[10]).not.toBe(0);
  expect(errors).toEqual([]);
});
