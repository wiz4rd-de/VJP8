// The desktop editor's host: the JUCE WebBrowserComponent bridge (plugin and standalone). The
// native side receives UI messages as the "vsx8" event and sends the view and notices back as
// "vsx8View" and "vsx8Notice" events.
import type { Host } from '../bridge';
import { loadFile } from '../files';
import { midiPresets, type ChosenMidiFile } from '../midi/presets';
import { store } from '../store.svelte';

interface JuceBackend {
  emitEvent(id: string, payload: unknown): void;
  addEventListener(id: string, fn: (payload: unknown) => void): unknown;
}
interface JuceWindow {
  __JUCE__?: { backend: JuceBackend; initialisationData: Record<string, unknown> };
}

// JSON with every non-ASCII character escaped (\uXXXX, surrogate pairs for astral ones), so the
// message is plain ASCII on its way to the native side. JUCE's Linux web view hands the page's
// message to the plugin through `juce::var (const char*)`, which reads UTF-8 bytes as Latin-1
// ("é" arrived as "Ã©", a rename saved "??"); the core's JSON reader decodes the escapes.
export function asciiJson(value: unknown): string {
  return JSON.stringify(value).replace(/[\u0080-\uffff]/g, (c) => '\\u' + c.charCodeAt(0).toString(16).padStart(4, '0'));
}

export function desktopHost(): Host | null {
  const juce = (window as unknown as JuceWindow).__JUCE__;
  if (!juce) return null;
  const backend = juce.backend;
  let seq = 0;
  const replies = new Map<number, (r: Record<string, unknown> | null) => void>();
  let noticeCb: (n: { notice: number; req: number }) => void = () => {};
  let status = $state('');  // reactive: the Settings status line updates while open
  backend.addEventListener('vsx8View', (p) => store.apply(String(p)));
  backend.addEventListener('vsx8Notice', (p) => {
    for (const n of JSON.parse(String(p)) as { notice: number; req: number }[]) noticeCb(n);
  });
  backend.addEventListener('vsx8Status', (p) => (status = String(p)));
  backend.addEventListener('vsx8Reply', (p) => {
    const r = JSON.parse(String(p)) as { id: number; reply: Record<string, unknown> | null };
    replies.get(r.id)?.(r.reply);
    replies.delete(r.id);
  });
  const call = (msg: Record<string, unknown>) =>
    new Promise<Record<string, unknown> | null>((resolve) => {
      const id = ++seq;
      replies.set(id, resolve);
      backend.emitEvent('vsx8', asciiJson({ id, msg }));
    });
  addEventListener('blur', () => void call({ t: 'uiBlur' }));
  const saveExport: Host['saveExport'] = async (name, text) => {
    const r = await call({ t: 'saveExport', name, text });
    if (r?.ok === true) return { name: typeof r.name === 'string' ? r.name : name };  // the file chosen
    return r?.error ? { error: String(r.error) } : null;
  };
  void call({ t: 'connect' });  // the native side answers with the complete state (R-S3)
  return {
    platform: 'desktop',
    standalone: (juce.initialisationData.vsx8Standalone as unknown[] | undefined)?.[0] === true,
    send: call,
    onNotice: (cb) => (noticeCb = cb),
    openFile: async () => (await call({ t: 'openFile' })) as unknown as string | null,
    loadFile: (f) => loadFile(call, f),
    saveExport,
    midiPresets: midiPresets({
      request: call,
      send: call,
      chooseFile: async () => (await call({ t: 'midiOpenFile' })) as unknown as ChosenMidiFile | null,
      saveExport,
      activeName: () => store.view?.midiMap.name ?? '',
    }),
    midiInput: () => true,
    openDevices: () => {
      void call({ t: 'openDevices' });
      return true;
    },
    statusLine: () => status,
  };
}
