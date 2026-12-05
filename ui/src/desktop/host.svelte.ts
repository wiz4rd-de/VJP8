// The desktop editor's host: the JUCE WebBrowserComponent bridge (plugin and standalone). The
// native side receives UI messages as the "vjp8" event and sends the view and notices back as
// "vjp8View" and "vjp8Notice" events.
import type { Host } from '../bridge';
import { store } from '../store.svelte';

interface JuceBackend {
  emitEvent(id: string, payload: unknown): void;
  addEventListener(id: string, fn: (payload: unknown) => void): unknown;
}
interface JuceWindow {
  __JUCE__?: { backend: JuceBackend; initialisationData: Record<string, unknown> };
}

export function desktopHost(): Host | null {
  const juce = (window as unknown as JuceWindow).__JUCE__;
  if (!juce) return null;
  const backend = juce.backend;
  let seq = 0;
  const replies = new Map<number, (r: Record<string, unknown> | null) => void>();
  let noticeCb: (n: { notice: number; req: number }) => void = () => {};
  let status = $state('');  // reactive: the Settings status line updates while open
  backend.addEventListener('vjp8View', (p) => store.apply(String(p)));
  backend.addEventListener('vjp8Notice', (p) => {
    for (const n of JSON.parse(String(p)) as { notice: number; req: number }[]) noticeCb(n);
  });
  backend.addEventListener('vjp8Status', (p) => (status = String(p)));
  backend.addEventListener('vjp8Reply', (p) => {
    const r = JSON.parse(String(p)) as { id: number; reply: Record<string, unknown> | null };
    replies.get(r.id)?.(r.reply);
    replies.delete(r.id);
  });
  const call = (msg: Record<string, unknown>) =>
    new Promise<Record<string, unknown> | null>((resolve) => {
      const id = ++seq;
      replies.set(id, resolve);
      backend.emitEvent('vjp8', JSON.stringify({ id, msg }));
    });
  addEventListener('blur', () => void call({ t: 'uiBlur' }));
  void call({ t: 'connect' });  // the native side answers with the complete state (R-S3)
  return {
    platform: 'desktop',
    standalone: (juce.initialisationData.vjp8Standalone as unknown[] | undefined)?.[0] === true,
    send: call,
    onNotice: (cb) => (noticeCb = cb),
    openFile: async () => (await call({ t: 'openFile' })) as unknown as string | null,
    saveExport: async (name, text) => {
      const r = await call({ t: 'saveExport', name, text });
      return r?.ok === true ? true : r?.error ? (`error:${String(r.error)}` as unknown as boolean) : false;
    },
    openDevices: () => {
      void call({ t: 'openDevices' });
      return true;
    },
    statusLine: () => status,
  };
}
