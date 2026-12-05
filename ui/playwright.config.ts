import { defineConfig, devices } from '@playwright/test';

// End-to-end UI criteria (SPEC §13): Playwright against the web build in Chromium and WebKit.
export default defineConfig({
  testDir: './tests/e2e',
  snapshotPathTemplate: '{testDir}/__screenshots__/{platform}/{arg}{ext}',
  timeout: 60_000,
  expect: { timeout: 5_000 },
  fullyParallel: false,
  workers: 1,
  retries: 0,
  reporter: [['list']],
  use: { baseURL: 'http://localhost:5173', viewport: { width: 1820, height: 650 } },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport: { width: 1820, height: 650 },
      launchOptions: { args: ['--autoplay-policy=no-user-gesture-required'] } } },
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport: { width: 1820, height: 650 } } },
  ],
  webServer: [
    {
      command: 'VJP8_TEST=1 npx vite --port 5173 --strictPort',
      url: 'http://localhost:5173',
      reuseExistingServer: false,
      timeout: 60_000,
    },
    {
      // the same page served without COOP/COEP (AC-SC2)
      command: 'VJP8_TEST=1 VJP8_NO_ISOLATION=1 npx vite --port 5174 --strictPort --bypass-lock',
      url: 'http://localhost:5174',
      reuseExistingServer: false,
      timeout: 60_000,
    },
  ],
});
