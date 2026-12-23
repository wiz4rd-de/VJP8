// The controller-map presets behind Host.midiPresets (SPEC R-M5), the same for the desktop and the web:
// the rules are the core's (core/src/maplibrary.h), the hosts supply the way to its storage and dialogs.
import { MAX_FILE_BYTES } from '../files';
import type { Host, MidiFailure, MidiFile, MidiPreset, MidiPresets } from '../bridge';

type Msg = Record<string, unknown>;
export type ChosenMidiFile = MidiFile | (MidiFailure & { file: string });

export interface PresetTransport {
  // A {"t":"midiPresets"} message to the library. Resolves when the change is stored.
  request(msg: Msg): Promise<Msg | null>;
  // A message to the instrument (Host.send).
  send(msg: Msg): Promise<Msg | null>;
  // The file dialog; null: cancelled.
  chooseFile(): Promise<ChosenMidiFile | null>;
  saveExport: Host['saveExport'];
  // The name of the active map as the UI shows it.
  activeName(): string;
}

// Reads a chosen or dropped file; whether it is a controller map is the core's to say.
export async function readMidiFile(f: File): Promise<ChosenMidiFile> {
  if (f.size > MAX_FILE_BYTES) return { file: f.name, error: 'malformed' };
  try {
    return { file: f.name, text: await f.text() };
  } catch {
    return { file: f.name, error: 'unreadable' };
  }
}

export function midiPresets(io: PresetTransport): MidiPresets {
  const request = async <T>(op: string, fields: Msg = {}): Promise<T | MidiFailure> => {
    const r = await io.request({ t: 'midiPresets', op, ...fields });
    return (r ?? { error: 'storage' }) as unknown as T | MidiFailure;
  };
  return {
    async list() {
      const r = (await request<object>('list')) as { presets?: MidiPreset[] } & Partial<MidiFailure>;
      const presets = r.presets ?? [];
      return r.error ? { presets, failure: { error: r.error, detail: r.detail } } : { presets };
    },
    async save(name, replace = false) {
      const r = await request<{ name: string }>('save', { name, replace });
      if (!('error' in r)) await io.send({ t: 'midiMapName', name: r.name });
      return r;
    },
    async load(name) {
      const r = await request<{ name: string; text: string }>('get', { name });
      if ('error' in r) return r;
      const loaded = await io.send({ t: 'midiMapLoad', text: r.text });
      return loaded?.status === 'loaded' ? { name: r.name } : { error: 'busy' };
    },
    async rename(name, to) {
      const r = await request<{ name: string; from: string }>('rename', { name, to });
      if ('error' in r) return r;
      if (io.activeName().toLowerCase() === r.from.toLowerCase()) await io.send({ t: 'midiMapName', name: r.name });
      return { name: r.name };
    },
    delete: (name) => request<{ name: string }>('delete', { name }),
    async import(from, options = {}) {
      const chosen = from instanceof File ? await readMidiFile(from) : (from ?? (await io.chooseFile()));
      if (!chosen || 'error' in chosen) return chosen;
      const { file, text } = chosen;
      const r = await request<{ name: string }>('import', { text, name: options.as, replace: options.replace ?? false });
      return 'error' in r ? { ...r, file, source: { file, text } } : { ...r, file };
    },
    async export(name) {
      const r = await request<MidiFile>('export', { name });
      if ('error' in r) return r;
      const saved = await io.saveExport(r.file, r.text);
      if (!saved) return null;
      return 'error' in saved ? { error: 'storage', detail: saved.error } : { file: saved.name };
    },
  };
}
