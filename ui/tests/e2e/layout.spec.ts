// AC-U1.1 (R-U1, §5.2): no control covers another, so every switch and rotary position can be
// clicked; every legend stays inside its box and is readable. Real mouse clicks, Chromium and WebKit.
import { expect, test, type Page } from '@playwright/test';
import { SECTIONS, type Control } from '../../src/layout';
import { probePanel, type Piece } from './geometry';
import { api, control, panelByte, start } from './helpers';

const controls: Control[] = SECTIONS.flatMap((s) => s.controls);
const sectionOf = new Map<string, string>();
for (const s of SECTIONS) {
  sectionOf.set(`group-${s.id}`, s.id);
  for (const c of s.controls) sectionOf.set(c.id, s.id);
}

async function setZoom(page: Page, zoom: number) {
  await api(page).send({ t: 'setting', id: 'zoom', v: zoom });
  await expect.poll(async () => (await api(page).view()).settings.zoom).toBe(zoom);
  await page.waitForTimeout(100);
}

// The probe plus: every text rect lies inside its section's box.
async function check(page: Page, label: string) {
  await page.mouse.move(0, 0);  // no hover tooltip
  const r = await page.evaluate(probePanel);
  const boxes: Record<string, { x: number; y: number; w: number; h: number }> = await page.evaluate(() =>
    Object.fromEntries([...document.querySelectorAll<HTMLElement>('[data-section]')].map((el) => {
      const b = el.getBoundingClientRect();
      return [el.dataset.section!, { x: b.x, y: b.y, w: b.width, h: b.height }];
    })));
  const outside = r.pieces.filter((p: Piece) => {
    if (p.kind !== 'text') return false;
    const b = boxes[sectionOf.get(p.root) ?? ''];
    if (!b) return true;
    const t = 0.5;
    return p.x < b.x - t || p.y < b.y - t || p.x + p.w > b.x + b.w + t || p.y + p.h > b.y + b.h + t;
  }).map((p: Piece) => `${p.root}:${p.what}`);
  // the probe sees every control that can be operated
  const hitRoots = new Set(r.pieces.filter((p: Piece) => p.kind === 'hit').map((p: Piece) => p.root));
  expect(controls.filter((c) => c.kind !== 'text' && !hitRoots.has(c.id)).map((c) => c.id), label).toEqual([]);
  expect.soft(r.overlaps, `${label}: overlapping controls`).toEqual([]);
  expect.soft(r.misses, `${label}: centre clicks that land on another control`).toEqual([]);
  expect.soft(outside, `${label}: text outside its box`).toEqual([]);
  return r.pieces;
}

test('AC-U1.1 no control or legend covers another (WHOLE, SPLIT, panel LOWER; 100 % and 50 %)', async ({ page }) => {
  await start(page);
  for (const zoom of [100, 50]) {
    await setZoom(page, zoom);
    await api(page).send({ t: 'btn', b: 16, shift: false });  // KEY MODE WHOLE
    await expect.poll(async () => (await api(page).view()).perf.keyMode).toBe(2);
    const pieces = await check(page, `WHOLE ${zoom} %`);
    // the legends the review found cut off or run together are whole and inside their boxes
    const texts = pieces.filter((p) => p.kind === 'text');
    const textOf = (root: string) => [...new Set(texts.filter((p) => p.root === root).map((p) => p.what.replace(/\s+/g, ' ')))].join(' ');
    expect(textOf('memProtectLed')).toBe('MEMORY PROTECT');
    expect(textOf('env1Kf')).toContain('KEY FOLLOW');
    expect(textOf('env1Pol')).toContain('POLARITY');
    expect(textOf('portaMode')).toMatch(/UPPER ONLY.*OFF.*ON/);
    await api(page).send({ t: 'btn', b: 15, shift: false });  // SPLIT
    await expect.poll(async () => (await api(page).view()).perf.keyMode).toBe(1);
    await check(page, `SPLIT ${zoom} %`);
    await api(page).send({ t: 'btn', b: 17, shift: false });  // PANEL MODE LOWER
    await expect.poll(async () => (await api(page).view()).perf.panelMode).toBe(0);
    await check(page, `SPLIT panel LOWER ${zoom} %`);
    await api(page).send({ t: 'btn', b: 18, shift: false });  // back to UPPER
  }
});

test('AC-U1.1 and R-U5 the badges of learn mode stay in their boxes and cover no other control', async ({ page }) => {
  await start(page);
  await control(page, 'midi').click();
  await expect(page.locator('[data-badge]')).toHaveCount(95);
  for (const zoom of [100, 50]) {
    await setZoom(page, zoom);
    const pieces = await check(page, `learn mode ${zoom} %`);
    const badges = await page.evaluate(() => [...document.querySelectorAll<HTMLElement>('[data-badge]')].map((el) => {
      const r = el.getBoundingClientRect();
      return { root: el.dataset.badge!, x: r.x, y: r.y, w: r.width, h: r.height, fits: el.scrollWidth <= el.clientWidth };
    }));
    const hit = (a: { x: number; y: number; w: number; h: number }, b: { x: number; y: number; w: number; h: number }) =>
      a.x + a.w > b.x + 0.5 && b.x + b.w > a.x + 0.5 && a.y + a.h > b.y + 0.5 && b.y + b.h > a.y + 0.5;
    const over: string[] = [];
    for (const b of badges) {
      if (!b.fits) over.push(`${b.root}: text wider than its badge`);
      for (const o of badges) if (o !== b && hit(b, o)) over.push(`${b.root} x badge ${o.root}`);
      const kind = controls.find((c) => c.id === b.root)!.kind;
      for (const p of pieces) {
        // its own badge text is a piece too; a button's badge lies on its cap, and nothing else of its own
        if (p.root === b.root && (p.what === 'badge' || /^(\d+|–)$/.test(p.what) && hit(b, p))) continue;
        if (p.root === b.root && kind === 'button' && p.kind === 'hit') continue;
        if (hit(b, p)) over.push(`${b.root} x ${p.root}:${p.what}`);
      }
    }
    expect.soft(over, `badges at ${zoom} %`).toEqual([]);
  }
});

// The field of a switch or rotary, read from the engine's view.
async function fieldOf(page: Page, c: Control): Promise<number> {
  const b = c.binding!;
  if (b.k === 'switch') return panelByte(page, b.f);
  return page.evaluate((key) => (window as any).__vsx8Test.view().perf[key], (b as { key: string }).key);
}

test('AC-U1.1 a real mouse click on every switch and rotary position sets its field', async ({ page }) => {
  await start(page);
  const posOf = (c: Control, i: number) =>
    page.locator(`[data-control="${c.id}"] ${c.kind === 'switch' ? '.hit' : '.pos'}`).nth(i);
  const click = async (c: Control, i: number) => {
    const b = (await posOf(c, i).boundingBox())!;
    await page.mouse.click(b.x + b.width / 2, b.y + b.height / 2);
  };
  for (const c of controls.filter((x) => x.kind === 'switch' || x.kind === 'rotary')) {
    const values = c.values!;
    for (let i = values.length - 1; i >= 0; i--) {
      // start from another position, so the click must change the field
      if ((await fieldOf(page, c)) === values[i]) {
        const j = (i + 1) % values.length;
        await click(c, j);
        await expect.poll(() => fieldOf(page, c), { message: `${c.aria} ${c.positions![j]}` }).toBe(values[j]);
      }
      await click(c, i);
      await expect.poll(() => fieldOf(page, c), { message: `${c.aria} ${c.positions![i]}` }).toBe(values[i]);
    }
  }
});
