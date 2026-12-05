// R-K2 / R-U1a: Space on a focused panel button. With keyboard play off it activates the button as
// usual; with play on it is the hold pedal and the button does not act.
import { expect, test } from '@playwright/test';
import { api, control, start } from './helpers';

test('R-K2 Space activates a focused panel button only while keyboard play is off', async ({ page }) => {
  await start(page);
  const view = () => api(page).view();
  await expect.poll(async () => (await view()).settings.keyboardPlay).toBe(1);  // web default: play on
  await page.keyboard.press('KeyM');  // play off
  await expect.poll(async () => (await view()).settings.keyboardPlay).toBe(0);
  await control(page, 'holdLower').focus();
  const hold = (await view()).perf.holdLower;
  await page.keyboard.press('Space');
  await expect.poll(async () => (await view()).perf.holdLower).toBe(hold ? 0 : 1);
  await page.keyboard.press('Space');
  await expect.poll(async () => (await view()).perf.holdLower).toBe(hold);
  await control(page, 'keyDual').focus();
  await page.keyboard.press('Space');
  await expect.poll(async () => (await view()).perf.keyMode).toBe(0);  // DUAL
  expect((await view()).pedal).toBe(false);
  // play on: Space holds the pedal and leaves the focused button alone
  await page.keyboard.press('KeyM');
  await expect.poll(async () => (await view()).settings.keyboardPlay).toBe(1);
  await control(page, 'keySplit').focus();
  await page.keyboard.down('Space');
  await expect.poll(async () => (await view()).pedal).toBe(true);
  await page.keyboard.up('Space');
  await expect.poll(async () => (await view()).pedal).toBe(false);
  expect((await view()).perf.keyMode).toBe(0);  // SPLIT not pressed
});
