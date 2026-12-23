// The controller-map presets of the web page (SPEC R-M5, R-D5) through the host, without a window.
import { expect, test, type Page } from '@playwright/test';
import fs from 'node:fs';
import type { MidiPresets } from '../../src/bridge';
import { api, start } from './helpers';

type Op = Exclude<keyof MidiPresets, 'import'>;
const run = (page: Page, op: Op, ...args: unknown[]) =>
  page.evaluate(([o, a]) => (window as any).__vsx8Test.midiPresets[o as string](...(a as unknown[])), [op, args] as const);
// Imports a file as a drop would hand it over.
const importFile = (page: Page, name: string, text: string, options = {}) =>
  page.evaluate(([n, t, o]) => (window as any).__vsx8Test.midiPresets.import(new File([t as string], n as string), o),
    [name, text, options] as const);
const names = async (page: Page) =>
  ((await run(page, 'list')).presets as { name: string; factory: boolean }[]).map((p) => (p.factory ? `[${p.name}]` : p.name));
const active = async (page: Page) => (await api(page).view()).midiMap;
const stored = (page: Page, write?: unknown) =>
  page.evaluate(async (w) => {
    const db: IDBDatabase = await new Promise((r) => {
      const q = indexedDB.open('vsx8', 1);
      q.onsuccess = () => r(q.result);
    });
    const os = db.transaction('state', 'readwrite').objectStore('state');
    if (w !== undefined) os.put(w, 'midi');
    const v = await new Promise((r) => {
      const q = os.get('midi');
      q.onsuccess = () => r(q.result);
    });
    db.close();
    return v;
  }, write);
const file = (name: string) =>
  `{\n  "vsx8midi": 1,\n  "name": "${name}",\n  "map": [\n    { "cc": 33, "control": "env1_a", "mode": "value" }\n  ]\n}\n`;

test('AC-M5.2 web: save, list, load, rename and delete; a preset survives a reload', async ({ page }) => {
  await start(page);
  expect(await names(page)).toEqual(['[VSX-8 classic]']);
  await api(page).send({ t: 'midiClear', control: 'vcf_freq' });
  await expect.poll(async () => (await active(page)).map.vcf_freq).toBeUndefined();
  expect(await run(page, 'save', 'My Oxygen')).toEqual({ name: 'My Oxygen' });
  await expect.poll(async () => (await active(page)).name).toBe('My Oxygen');
  // the list has the contents in the form of the view
  const list = (await run(page, 'list')).presets;
  expect(JSON.stringify(list[1].map)).toBe(JSON.stringify((await active(page)).map));
  expect(list[0].map.vcf_freq).toEqual({ cc: 74, mode: 'value' });
  // another name's preset and a factory preset are not replaced
  expect(await run(page, 'load', 'vsx-8 classic')).toEqual({ name: 'VSX-8 classic' });
  await expect.poll(async () => (await active(page)).map.vcf_freq).toEqual({ cc: 74, mode: 'value' });
  expect(await run(page, 'save', 'my oxygen')).toEqual({ error: 'exists', name: 'My Oxygen' });
  expect(await run(page, 'save', 'VSX-8 Classic', true)).toEqual({ error: 'factory', name: 'VSX-8 classic' });
  expect((await active(page)).name).toBe('VSX-8 classic');

  await page.reload();
  await start(page);
  expect(await names(page)).toEqual(['[VSX-8 classic]', 'My Oxygen']);
  expect(await run(page, 'load', 'My Oxygen')).toEqual({ name: 'My Oxygen' });
  await expect.poll(async () => (await active(page)).map.vcf_freq).toBeUndefined();
  expect(await run(page, 'rename', 'My Oxygen', 'Stage')).toEqual({ name: 'Stage' });
  await expect.poll(async () => (await active(page)).name).toBe('Stage');
  expect(await names(page)).toEqual(['[VSX-8 classic]', 'Stage']);
  expect(await run(page, 'delete', 'Stage')).toEqual({ name: 'Stage' });
  expect(await names(page)).toEqual(['[VSX-8 classic]']);
  expect(await run(page, 'load', 'Stage')).toEqual({ error: 'missing' });
  expect((await active(page)).name).toBe('Stage');  // the active map stays
});

test('AC-M5.2 web: import and export', async ({ page }) => {
  await start(page);
  const before = await active(page);
  expect(await importFile(page, 'x.vsx8midi', file('Mine'))).toEqual({ name: 'Mine', file: 'x.vsx8midi' });
  expect(await active(page)).toEqual(before);
  const again = await importFile(page, 'x.vsx8midi', file('MINE'));
  expect(again).toMatchObject({ error: 'exists', name: 'Mine', file: 'x.vsx8midi' });
  expect(await importFile(page, 'x.vsx8midi', file('MINE'), { as: 'Other' })).toMatchObject({ name: 'Other' });
  expect(await importFile(page, 'x.vsx8midi', file('Third'), { replace: true })).toMatchObject({ name: 'Third' });
  expect(await importFile(page, 'x.vsx8midi', '{"vsx8": 2}')).toMatchObject({ error: 'malformed', file: 'x.vsx8midi' });
  // 1 MiB of small values must not exhaust the core's memory
  expect(await importFile(page, 'big.vsx8midi', '{"vsx8midi":1,"name":"X","map":[' + '0,'.repeat(520000) + '0]}'))
    .toMatchObject({ error: 'malformed' });
  expect(await names(page)).toEqual(['[VSX-8 classic]', 'Mine', 'Other', 'Third']);
  const download = page.waitForEvent('download');
  expect(await run(page, 'export', 'mine')).toEqual({ file: 'Mine.vsx8midi' });
  expect(fs.readFileSync(await (await download).path(), 'utf8')).toBe(file('Mine'));
});

test('AC-M5.2 web: two tabs keep each other\'s presets; damaged entries stay', async ({ page, context }) => {
  await start(page);
  await stored(page, ['damaged', 7]);
  const second = await context.newPage();
  await start(second);
  // both tabs save at the same time, several times over
  const save = (p: Page, tab: string) =>
    p.evaluate((t) => Promise.all([1, 2, 3, 4].map((n) => (window as any).__vsx8Test.midiPresets.save(t + n))), tab);
  await Promise.all([save(page, 'A'), save(second, 'B')]);
  const all = ['[VSX-8 classic]', 'A1', 'A2', 'A3', 'A4', 'B1', 'B2', 'B3', 'B4'];
  expect(await names(page)).toEqual(all);
  expect(await names(second)).toEqual(all);
  const raw = (await stored(page)) as unknown[];
  expect(raw).toHaveLength(10);
  expect(raw.slice(0, 2)).toEqual(['damaged', 7]);
});

test('AC-M5.2 web: without storage the error is reported and the active map works', async ({ page }) => {
  await page.addInitScript(() => {
    Object.defineProperty(window, 'indexedDB', { get: () => undefined, configurable: true });
  });
  await start(page);
  const list = await run(page, 'list');
  expect(list.presets.map((p: { name: string }) => p.name)).toEqual(['VSX-8 classic']);
  expect(list.failure).toEqual({ error: 'storage', detail: 'browser storage' });
  expect(await run(page, 'save', 'X')).toEqual({ error: 'storage', detail: 'browser storage' });
  expect((await active(page)).name).toBe('VSX-8 classic');
  await api(page).send({ t: 'midi', port: 0, bytes: [0xb0, 74, 127] });
  await expect.poll(async () => (await api(page).view()).upper.b[10]).toBe(255);
  await api(page).send({ t: 'midiClear', control: 'vcf_freq' });
  await expect.poll(async () => (await active(page)).map.vcf_freq).toBeUndefined();
  expect(await run(page, 'load', 'VSX-8 classic')).toEqual({ name: 'VSX-8 classic' });
  await expect.poll(async () => (await active(page)).map.vcf_freq).toEqual({ cc: 74, mode: 'value' });
});

test('AC-M5.2 web: a write that fails changes neither the library nor the name', async ({ page }) => {
  await start(page);
  await run(page, 'save', 'Kept');
  await page.evaluate(() => {
    IDBObjectStore.prototype.put = () => {
      throw new DOMException('full', 'QuotaExceededError');
    };
  });
  expect(await run(page, 'save', 'Lost')).toEqual({ error: 'storage', detail: 'browser storage' });
  await expect.poll(async () => (await active(page)).name).toBe('Kept');
  expect(await names(page)).toEqual(['[VSX-8 classic]', 'Kept']);
});
