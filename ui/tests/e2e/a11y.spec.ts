// AC-U3.1: Tab order, visible focus ring, ARIA names (axe-core) on the panel and the overlays.
import AxeBuilder from '@axe-core/playwright';
import { expect, test, type Page } from '@playwright/test';
import { SECTIONS } from '../../src/layout';
import { controlKey } from '../../src/midi/controls';
import { MIDI_MOCK, control, enterLearn, start } from './helpers';

const NAME_RULES = ['aria-input-field-name', 'aria-command-name', 'aria-toggle-field-name', 'aria-meter-name',
  'aria-progressbar-name', 'aria-tooltip-name', 'aria-dialog-name', 'button-name', 'input-button-name', 'label',
  'link-name', 'select-name', 'image-alt', 'svg-img-alt', 'aria-required-attr', 'aria-valid-attr-value', 'aria-roles'];

// Tab from the first control to the last: every control once, in R-U3 order, with the focus ring.
async function tabThroughPanel(page: Page, browserName: string) {
  const expected = SECTIONS.flatMap((s) => s.controls)
    .filter((c) => !['display', 'text'].includes(c.kind))
    .map((c) => c.id);
  await control(page, expected[0]).focus();
  const seen: string[] = [];
  for (let i = 0; i < expected.length; i++) {
    const info = await page.evaluate(() => {
      const el = document.activeElement as HTMLElement;
      const cs = getComputedStyle(el);
      return { id: el.getAttribute('data-control'), width: cs.outlineWidth, style: cs.outlineStyle, color: cs.outlineColor };
    });
    seen.push(info.id ?? '?');
    expect(info.style, info.id ?? '').toBe('solid');
    expect(info.width, info.id ?? '').toBe('2px');
    expect(info.color, info.id ?? '').toBe('rgb(236, 232, 220)');  // --legend
    // Tab in WebKit needs the Option modifier to reach every element; Playwright's WebKit follows it with Tab.
    await page.keyboard.press(browserName === 'webkit' ? 'Alt+Tab' : 'Tab');
  }
  expect(seen).toEqual(expected);  // every control once, in R-U3 order
}

test('AC-U3.1 Tab order, focus ring and names', async ({ page, browserName }) => {
  await start(page);
  await tabThroughPanel(page, browserName);
  // axe-core: no missing names on the panel
  const panel = await new AxeBuilder({ page }).withRules(NAME_RULES).analyze();
  expect(panel.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target).join(' ')}`)).toEqual([]);
});

// the overlays: focus moves in, Tab visits every control once in reading order with the ring and stays
// inside (aria-modal), names and contrast; Esc returns the focus to where it was
for (const [btn, name, key] of [['bank', 'Bank manager', 'Alt+KeyB'], ['settings', 'Settings', 'Alt+Comma'], ['midi', 'MIDI', 'Enter']] as const) {
  test(`AC-U3.1 the overlay ${name}: focus, Tab order, names and contrast`, async ({ page }) => {
    await start(page);
    await control(page, btn).focus();
    await page.keyboard.press(key);
    const dialog = page.getByRole('dialog', { name });
    await expect(dialog).toBeVisible();
    // reading order is document order: every enabled, visible, tabbable element of the dialog
    const order = await dialog.evaluate((d) =>
      [...d.querySelectorAll<HTMLElement>('button, input, select, textarea, a[href], [tabindex]')]
        .filter((e) => e.tabIndex >= 0 && !(e as HTMLButtonElement).disabled && e.getClientRects().length > 0)
        .map((e, i) => (e.dataset.tabProbe = String(i))));
    expect(order.length, name).toBeGreaterThan(5);
    const visited: string[] = [];
    for (let i = 0; i <= order.length; i++) {
      const info = await page.evaluate(() => {
        const el = document.activeElement as HTMLElement;
        const cs = getComputedStyle(el);
        return { probe: el.dataset.tabProbe ?? `outside:${el.tagName}`, width: cs.outlineWidth, style: cs.outlineStyle,
          color: cs.outlineColor, label: el.getAttribute('aria-label') ?? el.textContent?.trim() ?? el.id };
      });
      visited.push(info.probe);
      if (i < order.length) {
        expect(info.style, `${name}: ${info.label}`).toBe('solid');
        expect(info.width, `${name}: ${info.label}`).toBe('2px');
        expect(info.color, `${name}: ${info.label}`).toBe('rgb(236, 232, 220)');  // --legend
      }
      await page.keyboard.press('Tab');
    }
    // every control once in order, then Tab wraps to the first: focus never leaves the overlay
    expect(visited, name).toEqual([...order, order[0]]);
    await page.keyboard.press('Shift+Tab');
    expect(await page.evaluate(() => (document.activeElement as HTMLElement).dataset.tabProbe)).toBe(order[0]);
    await page.keyboard.press('Shift+Tab');
    expect(await page.evaluate(() => (document.activeElement as HTMLElement).dataset.tabProbe)).toBe(order.at(-1));
    const r = await new AxeBuilder({ page }).include('[role="dialog"]').withRules([...NAME_RULES, 'color-contrast']).analyze();
    expect(r.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target).join(' ')}`), name).toEqual([]);
    await page.keyboard.press('Escape');
    await expect(dialog).toBeHidden();
    expect(await page.evaluate(() => document.activeElement?.getAttribute('data-control'))).toBe(btn);
  });
}

test('AC-U3.1 learn mode: Tab order, focus ring and the description of every control', async ({ page, browserName }) => {
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  await enterLearn(page);
  await tabThroughPanel(page, browserName);
  const map = await page.evaluate(() => (window as any).__vsx8Test.view().midiMap.map);
  let assignable = 0;
  for (const c of SECTIONS.flatMap((s) => s.controls).filter((x) => !['display', 'text'].includes(x.kind))) {
    const key = controlKey(c.id);
    if (key) assignable++;
    const want = !key ? '' : map[key] ? `CC ${map[key].cc}` : 'no CC';
    await expect(control(page, c.id), c.id).toHaveAccessibleDescription(want);
  }
  expect(assignable).toBe(95);
});

test('AC-U3.1 and R-U5 learn mode: names, descriptions, contrast and the live status line', async ({ page }) => {
  await page.addInitScript(MIDI_MOCK);
  await start(page);
  const status = page.locator('[data-learn-status]');
  await expect(status).toHaveAttribute('aria-live', 'polite');  // there before learn mode, so changes are announced
  await expect(status).toHaveText('');
  await expect(control(page, 'midi')).not.toHaveAttribute('aria-pressed');  // it opens a window, like BANK
  await enterLearn(page);
  await expect(control(page, 'midi')).toHaveAttribute('aria-pressed', 'true');
  await expect(control(page, 'vcfFreq')).toHaveAccessibleName('VCF CUTOFF FREQ');
  await expect(control(page, 'vcfFreq')).toHaveAccessibleDescription('CC 74');
  await expect(control(page, 'patch1')).toHaveAccessibleDescription('no CC');
  for (const id of ['bank', 'settings', 'tapeSave', 'tapeVerify', 'tapeLoad'])
    await expect(control(page, id), id).toHaveAttribute('aria-disabled', 'true');
  await expect(control(page, 'panelLower')).not.toHaveAttribute('aria-disabled', 'true');  // assignable, also in WHOLE
  await control(page, 'mix').click();
  await expect(status).toContainText('SOURCE MIX');
  const names = await new AxeBuilder({ page }).withRules(NAME_RULES).analyze();
  expect(names.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target).join(' ')}`)).toEqual([]);
  // the rendered colours of a badge with a CC, one without, and the status line; the armed badge's pair and
  // the tokens themselves: theme.test.ts
  const pairs = await page.evaluate(() => {
    const col = (sel: string) => getComputedStyle(document.querySelector(sel)!);
    return [['[data-badge="vcfFreq"]', '[data-badge="vcfFreq"]'], ['[data-badge="patch1"]', '[data-badge="patch1"]'],
      ['[data-learn-status]', '.panel']].map(([fg, bg]) => [col(fg).color, col(bg).backgroundColor]);
  });
  expect(pairs).toEqual([['rgb(236, 232, 220)', 'rgb(14, 14, 14)'], ['rgb(169, 164, 154)', 'rgb(14, 14, 14)'],
    ['rgb(236, 232, 220)', 'rgb(32, 31, 30)']]);
});
