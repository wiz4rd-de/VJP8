// Serves a web package with COOP/COEP (SPEC §15.2) and checks in headless Chromium that the page
// shows the start card, that a click dismisses it and that the panel lights (§5.7, F-1).
// Usage: node tools/ci/smoke_web.mjs <unpacked web package directory>
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { createRequire } from 'node:module';
import path from 'node:path';

const require = createRequire(new URL('../../ui/package.json', import.meta.url));
const { chromium } = require('@playwright/test');

const dir = path.resolve(process.argv[2] ?? '.');
const types = {
  '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css',
  '.wasm': 'application/wasm', '.json': 'application/json', '.svg': 'image/svg+xml',
  '.woff2': 'font/woff2', '.woff': 'font/woff', '.txt': 'text/plain', '.md': 'text/plain',
};
const server = createServer(async (req, res) => {
  const url = new URL(req.url, 'http://localhost');
  const file = path.join(dir, decodeURIComponent(url.pathname === '/' ? '/index.html' : url.pathname));
  if (!file.startsWith(dir)) { res.writeHead(403).end(); return; }
  try {
    const body = await readFile(file);
    res.writeHead(200, {
      'Content-Type': types[path.extname(file)] ?? 'application/octet-stream',
      'Cross-Origin-Opener-Policy': 'same-origin',
      'Cross-Origin-Embedder-Policy': 'require-corp',
    });
    res.end(body);
  } catch {
    res.writeHead(404).end();
  }
});
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const base = `http://localhost:${server.address().port}/`;

const card = 'Click or press any key to start VSX-8';
let failed = false;
const browser = await chromium.launch({ args: ['--autoplay-policy=no-user-gesture-required'] });
try {
  const page = await browser.newPage({ viewport: { width: 1820, height: 650 } });
  const errors = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  await page.goto(base);
  await page.getByText(card).waitFor({ state: 'visible', timeout: 15000 });
  console.log('start card shown');
  await page.mouse.click(3, 3);
  await page.getByText(card).waitFor({ state: 'hidden', timeout: 15000 });
  // The panel lights: the display shows the current slot.
  await page.waitForFunction(
    () => [...document.querySelectorAll('[data-digit]')].some((d) => (d.getAttribute('data-char') ?? '') !== ''),
    null, { timeout: 15000 });
  const alert = await page.locator('[role="alert"]').count();
  if (alert > 0) throw new Error(`failure message shown: ${await page.locator('[role="alert"]').first().innerText()}`);
  if (errors.length) throw new Error(`page errors: ${errors.join('; ')}`);
  console.log('past the start card: panel lit, no failure message');
} catch (e) {
  console.error(String(e));
  failed = true;
} finally {
  await browser.close();
  server.close();
}
process.exit(failed ? 1 : 0);
