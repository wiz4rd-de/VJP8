// Shared helpers for the end-to-end UI criteria.
import { expect, type Page } from '@playwright/test';

export interface TestApi {
  view(): any;
  send(msg: Record<string, unknown>): Promise<unknown>;
  rmsDb(): number;
  noAudio(): boolean;
  save(): Promise<void>;
}

// A Web MIDI test double (SPEC §10): one input that tests can inject into; records any send.
export const MIDI_MOCK = `
  (() => {
    const listeners = [];
    const input = { id: 'mock-in-1', name: 'Mock MIDI Input', state: 'connected', type: 'input', onmidimessage: null };
    const sent = [];
    const output = { id: 'mock-out', name: 'Mock Out', state: 'connected', type: 'output', send: (d) => sent.push(Array.from(d)) };
    const access = { inputs: new Map([[input.id, input]]), outputs: new Map([[output.id, output]]), onstatechange: null, sysexEnabled: false };
    window.__midiMock = {
      inject: (bytes) => input.onmidimessage && input.onmidimessage({ data: new Uint8Array(bytes) }),
      sent,
      access,
    };
    navigator.requestMIDIAccess = () => Promise.resolve(access);
  })();
`;
export const MIDI_REJECT = `navigator.requestMIDIAccess = () => Promise.reject(new DOMException('denied', 'SecurityError'));`;

export async function start(page: Page, query = '') {
  await page.goto('/' + query);
  await expect(page.getByText('Click or press any key to start VSX-8')).toBeVisible();
  await page.mouse.click(3, 3);
  await expect(page.getByText('Click or press any key to start VSX-8')).toBeHidden();
  await expect.poll(() => page.evaluate(() => !!(window as any).__vsx8Test?.view())).toBe(true);
}

export const api = (page: Page) => ({
  view: () => page.evaluate(() => (window as any).__vsx8Test.view()),
  send: (msg: Record<string, unknown>) => page.evaluate((m) => (window as any).__vsx8Test.send(m), msg),
  rms: () => page.evaluate(() => (window as any).__vsx8Test.rmsDb()),
});

export const control = (page: Page, id: string) => page.locator(`[data-control="${id}"]`);

export async function panelByte(page: Page, f: number): Promise<number> {
  return page.evaluate((field) => {
    const v = (window as any).__vsx8Test.view();
    const h = v.perf.panelMode === 1 ? v.upper : v.lower;
    return field < 24 ? h.b[field] : h.w[field - 24];
  }, f);
}

export async function display(page: Page): Promise<string> {
  let s = '';
  for (let i = 0; i < 4; i++) {
    const d = page.locator(`[data-digit="${i}"]`);
    const ch = (await d.getAttribute('data-char')) || '_';
    s += ch + ((await d.getAttribute('data-dp')) === '1' ? '.' : '');
  }
  return s;
}

export async function led(page: Page, i: number): Promise<boolean> {
  return page.evaluate((idx) => (window as any).__vsx8Test.view().leds[idx] === '1', i);
}

// Resets to first-run state with memory protect as given (fresh IndexedDB per test context).
export async function protect(page: Page, on: boolean) {
  await api(page).send({ t: 'perf', id: 'memProtect', v: on ? 1 : 0 });
}
