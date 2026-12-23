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

export const midiWindow = (page: Page) => page.getByRole('dialog', { name: 'MIDI' });

// Learn mode, through the MIDI window (R-U5, §5.8).
export async function enterLearn(page: Page) {
  await control(page, 'midi').click();
  await midiWindow(page).getByRole('button', { name: 'Learn' }).click();
  await expect(midiWindow(page)).toHaveCount(0);
  await expect(page.locator('[data-badge]')).toHaveCount(95);
}

export async function dropFiles(page: Page, files: { name: string; text: string }[]) {
  await page.evaluate((fs) => {
    const dt = new DataTransfer();
    for (const f of fs) dt.items.add(new File([f.text], f.name, { type: 'application/json' }));
    window.dispatchEvent(new DragEvent('dragover', { dataTransfer: dt, bubbles: true, cancelable: true }));
    window.dispatchEvent(new DragEvent('drop', { dataTransfer: dt, bubbles: true, cancelable: true }));
  }, files);
}

// Answers the file dialog that `open` brings up; null: Cancel.
export async function chooseFile(page: Page, open: () => Promise<void>, name: string, text: string | null) {
  const chooser = page.waitForEvent('filechooser');
  await open();
  const fc = await chooser;
  if (text === null) await fc.setFiles([]);
  else await fc.setFiles({ name, mimeType: 'application/json', buffer: Buffer.from(text) });
}
