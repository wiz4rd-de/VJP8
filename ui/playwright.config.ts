import { defineConfig, devices } from '@playwright/test';

// VJP8_PW_PORT moves both test servers (port and port + 1), so two checkouts can run the suite at once.
const port = Number(process.env.VJP8_PW_PORT ?? 5173);
const port2 = port + 1;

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
  use: { baseURL: `http://localhost:${port}`, viewport: { width: 1820, height: 650 } },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport: { width: 1820, height: 650 },
      launchOptions: { args: ['--autoplay-policy=no-user-gesture-required'] } } },
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport: { width: 1820, height: 650 } } },
  ],
  webServer: [
    {
      command: `VJP8_TEST=1 npx vite --port ${port} --strictPort --bypass-lock`,
      url: `http://localhost:${port}`,
      reuseExistingServer: false,
      timeout: 60_000,
    },
    {
      // the same page served without COOP/COEP (AC-SC2)
      command: `VJP8_TEST=1 VJP8_NO_ISOLATION=1 npx vite --port ${port2} --strictPort --bypass-lock`,
      url: `http://localhost:${port2}`,
      reuseExistingServer: false,
      timeout: 60_000,
    },
  ],
});
