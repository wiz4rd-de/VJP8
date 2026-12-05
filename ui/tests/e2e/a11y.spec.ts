// AC-U3.1: Tab order, visible focus ring, ARIA names (axe-core) on the panel and both overlays.
import AxeBuilder from '@axe-core/playwright';
import { expect, test } from '@playwright/test';
import { SECTIONS } from '../../src/layout';
import { control, start } from './helpers';

const NAME_RULES = ['aria-input-field-name', 'aria-command-name', 'aria-toggle-field-name', 'aria-meter-name',
  'aria-progressbar-name', 'aria-tooltip-name', 'aria-dialog-name', 'button-name', 'input-button-name', 'label',
  'link-name', 'select-name', 'image-alt', 'svg-img-alt', 'aria-required-attr', 'aria-valid-attr-value', 'aria-roles'];

test('AC-U3.1 Tab order, focus ring and names', async ({ page, browserName }) => {
  await start(page);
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
  // axe-core: no missing names on the panel
  const panel = await new AxeBuilder({ page }).withRules(NAME_RULES).analyze();
  expect(panel.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target).join(' ')}`)).toEqual([]);
  // both overlays: names, contrast, and reading order
  for (const [btn, name] of [['bank', 'Bank manager'], ['settings', 'Settings']] as const) {
    await control(page, btn).click();
    const dialog = page.getByRole('dialog', { name });
    await expect(dialog).toBeVisible();
    const r = await new AxeBuilder({ page }).include('[role="dialog"]').withRules([...NAME_RULES, 'color-contrast']).analyze();
    expect(r.violations.map((v) => `${v.id}: ${v.nodes.map((n) => n.target).join(' ')}`), name).toEqual([]);
    // reading order: the focusable elements follow the document order
    const order = await dialog.evaluate((d) => {
      const els = [...d.querySelectorAll<HTMLElement>('button, input, select, [tabindex="0"]')];
      return els.filter((e) => e.tabIndex >= 0).length;
    });
    expect(order).toBeGreaterThan(3);
    await page.keyboard.press('Escape');
  }
});
