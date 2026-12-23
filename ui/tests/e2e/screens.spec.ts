// AC-SC1: screenshots at 50, 100 and 200 % in WHOLE and SPLIT, learn mode and the three overlays, within
// 0.1 % of the committed baselines (Chromium; the CI criterion is Chromium on Linux).
import { expect, test, type Page } from '@playwright/test';
import { MIDI_MOCK, api, control, enterLearn, start } from './helpers';

test.skip(({ browserName }) => browserName !== 'chromium', 'AC-SC1 is defined for Chromium');

const shot = (page: Page, name: string) =>
  expect(page).toHaveScreenshot(name, {
    maxDiffPixelRatio: 0.001,
    animations: 'disabled',
    caret: 'hide',
    mask: [page.locator('.lfo-leds')],  // the LFO RATE LEDs follow the running LFOs
  });

async function prepare(page: Page, zoom: number, w: number, h: number) {
  await page.setViewportSize({ width: w, height: h });
  await start(page);
  await api(page).send({ t: 'setting', id: 'zoom', v: zoom });
  await page.mouse.move(w - 2, h - 2);  // no hover tooltip
  await page.waitForTimeout(300);
}

for (const [zoom, w, h] of [[50, 910, 325], [100, 1820, 650], [200, 3640, 1300]] as const) {
  test(`AC-SC1 panel at ${zoom} % in WHOLE and SPLIT`, async ({ page }) => {
    await prepare(page, zoom, w, h);
    await shot(page, `panel-whole-${zoom}.png`);
    await api(page).send({ t: 'btn', b: 15, shift: false });  // KEY MODE SPLIT
    await expect.poll(async () => (await api(page).view()).perf.keyMode).toBe(1);
    await page.waitForTimeout(200);
    await shot(page, `panel-split-${zoom}.png`);
  });
}

test('AC-SC1 learn mode at 100 % with SOURCE MIX armed', async ({ page }) => {
  await page.addInitScript(MIDI_MOCK);
  await prepare(page, 100, 1820, 650);
  await enterLearn(page);
  await control(page, 'mix').click();
  await expect(page.locator('[data-badge="mix"]')).toHaveClass(/armed/);
  await page.mouse.move(1818, 648);
  await page.waitForTimeout(200);
  await shot(page, 'panel-learn-100.png');  // the blinking badge is shot in its on phase
});

test('AC-SC1 the bank manager, Settings and the MIDI window at 100 %', async ({ page }) => {
  await prepare(page, 100, 1820, 650);
  await control(page, 'bank').click();
  await page.mouse.move(1818, 648);
  await page.waitForTimeout(200);
  await shot(page, 'bank-manager-100.png');
  await page.keyboard.press('Escape');
  await control(page, 'settings').click();
  await page.mouse.move(1818, 648);
  await page.waitForTimeout(200);
  await shot(page, 'settings-100.png');
  await page.keyboard.press('Escape');
  await control(page, 'midi').click();
  await page.mouse.move(1818, 648);
  await page.waitForTimeout(200);
  await shot(page, 'midi-window-100.png');
});
