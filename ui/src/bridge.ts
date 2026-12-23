// The UI side of the bridge.
import type { MapAssignments } from './store.svelte';

// A preset of the controller map (SPEC R-M5). `map` has the form of `store.view.midiMap.map` and the same
// order, so the active map is edited exactly when JSON.stringify of the two differs.
export interface MidiPreset {
  name: string;
  factory: boolean;  // cannot be replaced, renamed or deleted
  map: MapAssignments;
}
// A chosen .vsx8midi file.
export interface MidiFile {
  file: string;
  text: string;
}
// Why an operation did nothing.
export interface MidiFailure {
  // name: the new name is empty. exists: another preset has it; ask, then call again with replace.
  // factory: a factory preset has it. missing: no such preset (deleted elsewhere). malformed: not a
  // controller-map file. unreadable: the file could not be read. storage: the presets could not be read or
  // written. busy: the core did not take the map, or another VSX-8 holds the folder; try again.
  error: 'name' | 'exists' | 'factory' | 'missing' | 'malformed' | 'unreadable' | 'storage' | 'busy';
  name?: string;      // exists, factory: the name as that preset spells it
  detail?: string;    // storage: the path, or "browser storage"
  source?: MidiFile;  // a failed import: the file, for another import() with replace or another name
}
// The library of controller-map presets, shared by all instances (desktop) or tabs (web). Names have 1 to
// 24 characters and are unique without regard to case; each operation normalises (§4.4) and checks them,
// and returns the name in use. No operation overwrites a preset unless `replace` is true, and none
// throws. Another instance may change the library at any time: call list() when the window opens and after
// each operation.
export interface MidiPresets {
  // The factory presets first, then the saved ones by name. With `failure` set the saved ones could not
  // be read; the factory presets still work.
  list(): Promise<{ presets: MidiPreset[]; failure?: MidiFailure }>;
  // Saves the active map under a name; the active map then has that name.
  save(name: string, replace?: boolean): Promise<{ name: string } | MidiFailure>;
  // Makes a preset the active map. Ends a pending learn.
  load(name: string): Promise<{ name: string } | MidiFailure>;
  // An active map of that name is renamed with it.
  rename(name: string, to: string): Promise<{ name: string } | MidiFailure>;
  delete(name: string): Promise<{ name: string } | MidiFailure>;
  // Adds a file to the library, under its own name or `as`; the active map stays (load() follows if
  // wanted). Without `from` the file dialog opens; null: cancelled. `file` is the file's name.
  import(from?: File | MidiFile, options?: { as?: string; replace?: boolean }):
    Promise<{ name: string; file: string } | (MidiFailure & { file: string }) | null>;
  // Writes a preset, or without a name the active map, as saveExport does (null: cancelled). `file` is the
  // name of the file written.
  export(name?: string): Promise<{ file: string } | MidiFailure | null>;
}

// One interface for the web page (WASM core in the page) and the desktop editor (JUCE WebBrowserComponent).
export interface Host {
  readonly platform: 'web' | 'desktop';
  // Desktop: true in the standalone app, which has the device selector (§5.6).
  readonly standalone?: boolean;
  // Sends one UI message (src/bridge.h handleUiMessage) and returns the reply, if any.
  send(msg: Record<string, unknown>): Promise<Record<string, unknown> | null>;
  // Registers the callback for bank-manager notices.
  onNotice(cb: (n: { notice: number; req: number }) => void): void;
  // Opens the file dialog and loads the chosen file (resolves with the notice text).
  openFile(): Promise<string | null>;
  // Loads a patch or bank file that was dropped, or chosen in the page. The outcome of `loaded` follows as
  // the notice `req`.
  loadFile(f: File): Promise<{ status: string; req: number }>;
  // Writes an export (desktop: save dialog; web: download). Resolves with the name of the file
  // written (desktop: the one chosen in the dialog), the path that could not be written, or null
  // when the dialog was cancelled.
  saveExport(name: string, text: string): Promise<{ name: string } | { error: string } | null>;
  // The controller-map presets (R-M5).
  readonly midiPresets: MidiPresets;
  // Whether a MIDI input can be received from. Desktop: always true, the host or the device selector decides.
  midiInput(): boolean;
  // Opens the device selector (standalone) or returns false.
  openDevices(): boolean;
  // A one-line status for Settings ("Could not save state: ..."), or "".
  statusLine(): string;
}

// Shown where MIDI is needed and there is none (§5.6, R-U5).
export const NO_MIDI = 'MIDI not available — use the computer keyboard.';

let current: Host | null = null;
export function setHost(h: Host) {
  current = h;
}
export function host(): Host {
  if (!current) throw new Error('no host');
  return current;
}
export function send(msg: Record<string, unknown>) {
  return current ? current.send(msg) : Promise.resolve(null);
}
