// The desktop editor's page (SPEC R-S3, §9.4 UI bridge) with a stand-in for the JUCE
// WebBrowserComponent backend (`window.__JUCE__`), so the bundle runs as it does in the plugin.
import { expect, test } from '@playwright/test';
import { dropFiles, start } from './helpers';

// The stand-in: records what the page sends, answers every message, and lets the test emit the
// native events (`vsx8View`, ...).
const juceStandIn = () => {
  const listeners: Record<string, ((p: unknown) => void)[]> = {};
  const w = window as any;
  w.__sent = [] as string[];
  w.__replies = {} as Record<string, unknown>;  // a test's replies by message type, or type:op (default {})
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
        const reply = w.__replies[`${m.msg?.t}:${m.msg?.op}`] ?? w.__replies[m.msg?.t] ?? {};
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

test('F-13 desktop: a dropped patch or bank file is sent to the native side and reported', async ({ page }) => {
  const errors: string[] = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  await desktopPage(page);
  await page.evaluate(() => ((window as any).__replies.loadFile = { t: 'loadFile', status: 'loaded', req: 0 }));
  await dropFiles(page, [{ name: 'lead.vsx8', text: '{"é": 1}' }]);
  const bank = page.getByRole('dialog', { name: 'Bank manager' });
  await expect(bank).toBeVisible();
  const loads = () => page.evaluate(() => ((window as any).__sent as string[]).map((s) => JSON.parse(s).msg).filter((m) => m.t === 'loadFile'));
  await expect.poll(loads).toHaveLength(1);
  const [sent] = await loads();
  expect(sent).toMatchObject({ name: 'lead.vsx8', text: '{"é": 1}' });
  await page.evaluate((req) => (window as any).__emitNative('vsx8Notice', JSON.stringify([{ notice: 2, req }])), sent.req);
  await expect(bank.getByRole('status')).toHaveText('Loaded lead.vsx8');
  await page.evaluate(() => ((window as any).__replies.loadFile = { t: 'loadFile', status: 'malformed', req: 0 }));
  await dropFiles(page, [{ name: 'x.vsx8bank', text: '{}' }]);
  await expect(bank.getByRole('status')).toHaveText('Not a VSX-8 file: x.vsx8bank');
  expect(errors).toEqual([]);
});

test('AC-SC4 desktop: the MIDI window over the native library and dialogs', async ({ page }) => {
  await desktopPage(page);
  await page.evaluate(() => {
    const r = (window as any).__replies;
    r['midiPresets:list'] = { presets: [{ factory: true, name: 'VSX-8 classic', map: {} }], error: 'storage', detail: '/presets' };
    r['midiPresets:save'] = { error: 'busy' };
    r['midiPresets:export'] = { file: 'VSX-8 classic.vsx8midi', text: '{"é":1}' };
    r.saveExport = { ok: true, name: 'oxygen.vsx8midi' };
    r.midiOpenFile = { file: 'x.vsx8midi', error: 'malformed' };
  });
  await page.locator('[data-control="midi"]').click();
  const midi = page.getByRole('dialog', { name: 'MIDI' });
  const status = midi.getByRole('status');
  await expect(midi.getByText('Could not read /presets')).toBeVisible();  // the factory presets still work
  await expect(midi.getByRole('button', { name: 'VSX-8 classic' })).toBeVisible();
  // the export's notice names the file chosen; a failed write names the path; Cancel says nothing
  await midi.getByRole('button', { name: 'Export active map…' }).click();
  await expect(status).toHaveText('Exported oxygen.vsx8midi');
  await page.evaluate(() => ((window as any).__replies.saveExport = { error: '/nope/x.vsx8midi' }));
  await midi.getByRole('button', { name: 'Export active map…' }).click();
  await expect(status).toHaveText('Could not write /nope/x.vsx8midi');
  await page.evaluate(() => ((window as any).__replies.saveExport = { ok: false }));  // cancelled
  await midi.getByRole('button', { name: 'Export active map…' }).click();
  await expect.poll(() => page.evaluate(() => ((window as any).__sent as string[]).filter((m) => JSON.parse(m).msg.t === 'saveExport').length)).toBe(3);
  await page.waitForTimeout(100);
  await expect(status).toHaveText('Could not write /nope/x.vsx8midi');
  await midi.getByRole('button', { name: 'Import…' }).click();
  await expect(status).toHaveText('Not a VSX-8 MIDI map: x.vsx8midi');
  await page.evaluate(() => ((window as any).__replies.midiOpenFile = { file: 'y.vsx8midi', error: 'unreadable' }));
  await midi.getByRole('button', { name: 'Import…' }).click();
  await expect(status).toHaveText('Could not read y.vsx8midi');
  // another VSX-8 holds the folder
  await midi.getByRole('button', { name: 'Save as…' }).click();
  await page.keyboard.type('Mine');
  await page.keyboard.press('Enter');
  await expect(status).toHaveText('VSX-8 is busy. Try again.');
  // a dropped map goes to the library, not to the bank manager
  await page.keyboard.press('Escape');
  await page.evaluate(() => ((window as any).__replies['midiPresets:import'] = { name: 'Dropped' }));
  await dropFiles(page, [{ name: 'D.VSX8MIDI', text: '{"é":2}' }]);
  await expect(status).toHaveText('Imported “Dropped”');
  const sent = await page.evaluate(() => ((window as any).__sent as string[]).map((s) => JSON.parse(s).msg));
  expect(sent.find((m) => m.t === 'saveExport')).toMatchObject({ name: 'VSX-8 classic.vsx8midi', text: '{"é":1}' });
  expect(sent.find((m) => m.op === 'import')).toMatchObject({ text: '{"é":2}', replace: false });
  expect(sent.filter((m) => m.t === 'loadFile')).toEqual([]);
});
