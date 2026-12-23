// The overlays in a window of another shape than the panel (§5.1 letterbox, §5.5 "a click outside
// the overlay closes it") and the Settings dropdowns' colours on every engine (§5.6, §11).
import { expect, test, type Page } from '@playwright/test';
import { control, start } from './helpers';

const dialog = (page: Page, name: string) => page.getByRole('dialog', { name });

test('§5.5 in a letterboxed window the scrim covers the bands, and a click there closes the overlay', async ({ page, browserName }) => {
  await page.setViewportSize({ width: 1519, height: 784 });  // dark bands above and below the canvas
  await start(page);
  for (const [button, name] of [['bank', 'Bank manager'], ['settings', 'Settings'], ['midi', 'MIDI']] as const) {
    await control(page, button).click();
    await expect(dialog(page, name)).toBeVisible();
    // the band below the panel is darkened by the scrim, like the panel itself
    const below = await page.evaluate(() => {
      const el = document.elementFromPoint(760, 775) as HTMLElement | null;
      return { cls: el?.className ?? '', bg: el ? getComputedStyle(el).backgroundColor : '' };
    });
    expect(below.cls).toContain('scrim');
    expect(below.bg).not.toBe('rgba(0, 0, 0, 0)');
    // a click in the band closes the overlay
    await page.mouse.click(760, 775);
    await expect(dialog(page, name)).toBeHidden();
    if (browserName === 'chromium' || button === 'midi') await expect(control(page, button)).toBeFocused();  // WebKit does not focus a clicked button
  }
  // a click inside the overlay does not close it
  await control(page, 'settings').click();
  await dialog(page, 'Settings').getByRole('heading', { name: 'SETTINGS' }).click();
  await expect(dialog(page, 'Settings')).toBeVisible();
});

test('§5.6 the Settings dropdowns are light text on the dark box on every engine', async ({ page }) => {
  await start(page);
  await control(page, 'settings').click();
  const selects = dialog(page, 'Settings').locator('select');
  expect(await selects.count()).toBeGreaterThan(0);
  const styles = await selects.evaluateAll((els) =>
    els.map((el) => {
      const s = getComputedStyle(el);
      const o = getComputedStyle(el.querySelector('option')!);
      return {
        id: el.id, appearance: s.appearance || (s as any).webkitAppearance, scheme: s.colorScheme,
        color: s.color, bg: s.backgroundColor, arrow: s.backgroundImage.includes('gradient'),
        optColor: o.color, optBg: o.backgroundColor,
      };
    }),
  );
  for (const s of styles) {
    // drawn by the page (WebKitGTK ignores a native select's background but keeps its colour)
    expect(s, s.id).toMatchObject({
      appearance: 'none', scheme: 'dark', color: 'rgb(236, 232, 220)', bg: 'rgb(12, 12, 12)', arrow: true,
      optColor: 'rgb(236, 232, 220)', optBg: 'rgb(12, 12, 12)',
    });
  }
});
