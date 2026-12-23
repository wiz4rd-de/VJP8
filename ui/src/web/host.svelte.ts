// The web page's host (SPEC §5.7, §9.4, §15.2, R-D5, F-1, F-15): loads the WASM core, starts audio
// on the first gesture, runs the core without audio when the context fails, keeps the state in
// IndexedDB, and connects Web MIDI.
import type { Host } from '../bridge';
import { midiPresets, readMidiFile } from '../midi/presets';
import { store } from '../store.svelte';

declare const __VSX8_TEST__: boolean;

interface Module {
  _vsx8_init(rate: number, kbd: number): void;
  _vsx8_load_state(ptr: number, len: number): number;
  _vsx8_save_state(): number;
  _vsx8_state_size(): number;
  _vsx8_model_gen(): number;
  _vsx8_ui(ptr: number): number;
  _vsx8_midi_presets(ptr: number, stored: number): number;
  _vsx8_view(complete: number): number;
  _vsx8_events(): number;
  _vsx8_start_audio(ctx: number): void;
  _vsx8_fallback_tick(now: number): number;
  _vsx8_audio_blocks(): number;
  _malloc(n: number): number;
  _free(p: number): void;
  HEAPU8: Uint8Array;
  UTF8ToString(p: number): string;
  stringToUTF8(s: string, p: number, max: number): void;
  lengthBytesUTF8(s: string): number;
  emscriptenRegisterAudioObject(o: unknown): number;
  onVsx8Node?: (node: AudioNode | null) => void;
}

export type WebFailure = 'isolation' | 'worklet' | 'wasm' | null;

const DB = 'vsx8';
const STORE = 'state';
const LEGACY_DB = 'vjp8';  // the database of VJP8, the name before the rename (D-124)

function openDb(name = DB): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    if (typeof indexedDB === 'undefined') return reject(new Error('no IndexedDB'));
    const req = indexedDB.open(name, 1);
    req.onupgradeneeded = () => req.result.createObjectStore(STORE);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error ?? new Error('IndexedDB open failed'));
  });
}

// With no state of its own, the page takes over the state VJP8 saved before the rename (D-124). It
// reads it and leaves it; the next save writes it to DB. The legacy database is opened only if it
// exists, so the page never creates it.
async function readLegacyState(): Promise<Uint8Array | undefined> {
  if (typeof indexedDB.databases !== 'function') return undefined;
  const names = (await indexedDB.databases()).map((d) => d.name);
  if (!names.includes(LEGACY_DB)) return undefined;
  const db = await openDb(LEGACY_DB);
  try {
    const v = await new Promise<unknown>((resolve, reject) => {
      const r = db.transaction(STORE, 'readonly').objectStore(STORE).get('current');
      r.onsuccess = () => resolve(r.result);
      r.onerror = () => reject(r.error);
    });
    if (v instanceof Uint8Array) return v;
    if (v instanceof ArrayBuffer) return new Uint8Array(v);
    return undefined;
  } finally {
    db.close();
  }
}

export class WebHost implements Host {
  readonly platform = 'web' as const;
  private m: Module | null = null;
  private noticeCb: (n: { notice: number; req: number }) => void = () => {};
  private savedGen = -1;
  private changeAt = 0;
  private firstUnsavedAt = 0;
  private lastGen = -1;
  saveFailed = $state(false);
  noAudio = $state(false);
  midiAvailable = $state(true);
  midiInputs = $state<{ id: string; name: string; enabled: boolean }[]>([]);
  private midiAccess: MIDIAccess | null = null;
  private portIndex = new Map<string, number>();
  private enabledIds: string[] | null = null;
  private analyser: AnalyserNode | null = null;
  private ctx: AudioContext | null = null;
  private db: IDBDatabase | null = null;

  // Checks the environment, loads the WASM core, creates the instrument and loads the saved state,
  // all before the first gesture (F-1 step 3), so the panel behind the start card shows the saved
  // positions (R-S3); the display stays blank and the LEDs off until the gesture (§5.7). Returns the
  // failure to show, if any.
  async load(): Promise<WebFailure> {
    if (!window.crossOriginIsolated) return 'isolation';
    if (typeof AudioWorkletNode === 'undefined') return 'worklet';
    try {
      const url = new URL('vsx8.js', document.baseURI).href;
      const factory = (await import(/* @vite-ignore */ url)).default as (o: object) => Promise<Module>;
      this.m = await factory({ locateFile: (f: string) => new URL(f, document.baseURI).href });
    } catch {
      return 'wasm';
    }
    const m = this.m;
    // The context is created suspended, only for its sample rate; it is resumed by the gesture.
    try {
      if (__VSX8_TEST__ && new URLSearchParams(location.search).has('noaudio')) throw new Error('forced');
      this.ctx = new AudioContext({ latencyHint: 'interactive' });
    } catch {
      this.ctx = null;
    }
    m._vsx8_init(this.ctx ? this.ctx.sampleRate : 48000, 1);
    // Loading renders one control step, so the first view already shows the loaded state (R-S3).
    // Then the core stands still until the panel lights: its time (the 2 s of a display message such
    // as rE, the LFOs) starts then. Nothing is saved before the gesture: nothing can change, and a
    // reset state (rE) must not overwrite the stored one before the user has seen it.
    await this.loadState();
    this.pollLoop();
    if (__VSX8_TEST__) this.exposeTest();
    return null;
  }

  // Saving (F-15), from the gesture on: 1 s after the last change, at least every 5 s, and a final
  // save. The final save's transaction starts inside the handler, on the open connection; WebKit
  // drops a transaction started in pagehide during a reload, so beforeunload saves as well (it never
  // asks to stay on the page).
  private startSaving() {
    setInterval(() => this.saveTick(), 200);
    addEventListener('visibilitychange', () => {
      if (document.visibilityState === 'hidden') void this.save();
    });
    addEventListener('pagehide', () => void this.save());
    addEventListener('beforeunload', () => void this.save());
  }

  // The first gesture: start audio (or run without it) and request Web MIDI. Called synchronously
  // from the gesture's event, so the context is resumed inside it.
  start(): Promise<void> {
    const m = this.m!;
    const ctx = this.ctx;
    const resumed = ctx ? ctx.resume() : null;
    void this.startMidi();
    this.startSaving();
    // The core's time starts when the panel lights (when this resolves), also after a slow or failed
    // context start; from then it runs without audio whenever no audio callback has rendered for
    // 50 ms (§9.4).
    const runCore = () => setInterval(() => m._vsx8_fallback_tick(performance.now()), 10);
    return (async () => {
      let running = false;
      if (ctx && resumed) {
        try {
          await Promise.race([resumed, new Promise((_, rej) => setTimeout(() => rej(new Error('timeout')), 2000))]);
          running = ctx.state === 'running';
        } catch {
          running = false;
        }
      }
      runCore();
      if (!ctx || !running) {
        this.noAudio = true;  // "No audio output available." Everything else works (§5.7)
        return;
      }
      m.onVsx8Node = (node) => {
        if (!node) {
          this.noAudio = true;
          return;
        }
        if (__VSX8_TEST__) {
          this.analyser = ctx.createAnalyser();
          this.analyser.fftSize = 2048;
          node.connect(this.analyser);
          this.analyser.connect(ctx.destination);
        } else {
          node.connect(ctx.destination);
        }
      };
      m._vsx8_start_audio(m.emscriptenRegisterAudioObject(ctx));
    })();
  }

  // One polling loop, at most 60 Hz (R-S3); a timer, so it also runs while the page is hidden.
  private pollLoop() {
    let complete = true;
    const tick = () => {
      const json = this.call(this.m!._vsx8_view(complete ? 1 : 0));
      complete = false;
      store.apply(json);
      const ev = JSON.parse(this.call(this.m!._vsx8_events())) as { notice: number; req: number }[];
      for (const e of ev) this.noticeCb(e);
    };
    const loop = () => {
      tick();
      setTimeout(loop, 17);
    };
    loop();
  }

  private call(ptr: number): string {
    return this.m!.UTF8ToString(ptr);
  }

  private withString<T>(s: string, f: (p: number) => T): T {
    const m = this.m!;
    const n = m.lengthBytesUTF8(s) + 1;
    const p = m._malloc(n);
    m.stringToUTF8(s, p, n);
    try {
      return f(p);
    } finally {
      m._free(p);
    }
  }

  async send(msg: Record<string, unknown>) {
    if (!this.m) return null;
    const reply = this.withString(JSON.stringify(msg), (p) => this.call(this.m!._vsx8_ui(p)));
    return reply ? (JSON.parse(reply) as Record<string, unknown>) : null;
  }

  onNotice(cb: (n: { notice: number; req: number }) => void) {
    this.noticeCb = cb;
  }

  // The browser's file picker; resolves with null on Cancel.
  chooseFile(accept = '.vsx8,.vsx8bank,.vjp8,.vjp8bank'): Promise<File | null> {  // .vjp8*: from before the rename (D-124)
    return new Promise((resolve) => {
      const input = document.createElement('input');
      input.type = 'file';
      input.accept = accept;
      input.addEventListener('change', () => resolve(input.files?.[0] ?? null));
      input.addEventListener('cancel', () => resolve(null));
      input.click();
    });
  }

  async openFile(): Promise<string | null> {
    const f = await this.chooseFile();
    if (!f) return null;
    await this.loadFile(f);
    return f.name;
  }

  // Reads a chosen or dropped file and loads it; the result arrives as a notice (F-13).
  async loadFile(f: File): Promise<{ status: string; req: number }> {
    const req = Math.floor(Math.random() * 1e9);
    let text = '';
    if (f.size > (1 << 20)) {
      await this.send({ t: 'fileError' });
      return { status: 'malformed', req };
    }
    try {
      text = await f.text();
    } catch {
      await this.send({ t: 'fileError' });
      return { status: 'unreadable', req };
    }
    const r = await this.send({ t: 'loadFile', name: f.name, text, req });
    return { status: String(r?.status ?? 'malformed'), req };
  }

  lastExport = '';  // test builds read the requested download name

  async saveExport(name: string, text: string) {
    this.lastExport = name;
    const blob = new Blob([text], { type: 'application/json' });
    const a = document.createElement('a');
    a.href = URL.createObjectURL(blob);
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 1000);
    return { name };
  }

  readonly midiPresets = midiPresets({
    request: (msg) => this.presetRequest(msg),
    send: (msg) => this.send(msg),
    chooseFile: async () => {
      const f = await this.chooseFile('.vsx8midi');
      return f && readMidiFile(f);
    },
    saveExport: (name, text) => this.saveExport(name, text),
    activeName: () => store.view?.midiMap.name ?? '',
  });

  // One preset message (core/src/maplibrary.h): the core works on the stored array, which is read, changed
  // and written in one transaction, so another tab's presets are never lost (R-D5). When the storage
  // fails, the core answers without it.
  private async presetRequest(msg: Record<string, unknown>): Promise<Record<string, unknown> | null> {
    const m = this.m;
    if (!m) return null;
    const core = (stored: unknown[] | null) =>
      JSON.parse(this.withString(JSON.stringify(msg), (p) =>
        this.withString(JSON.stringify(stored && stored.map((s) => (typeof s === 'string' ? s : ''))), (q) =>
          this.call(m._vsx8_midi_presets(p, q))))) as {
        reply: Record<string, unknown>;
        edit: { at: number; text: string | null } | null;
      };
    const mode = ['list', 'get', 'export'].includes(String(msg.op)) ? 'readonly' : 'readwrite';
    try {
      let tx: IDBTransaction | null = null;
      try {
        tx = this.db?.transaction(STORE, mode) ?? null;
      } catch {
        this.db = null;  // the connection was closed under us
      }
      if (!tx) {
        this.db = await this.connect();
        tx = this.db.transaction(STORE, mode);
      }
      return await new Promise((resolve, reject) => {
        const os = tx.objectStore(STORE);
        let reply: Record<string, unknown> = {};
        const read = os.get('midi');
        read.onsuccess = () => {
          const v = read.result as unknown;
          const stored: unknown[] = Array.isArray(v) ? v : v === undefined ? [] : [v];
          const r = core(stored);
          reply = r.reply;
          if (!r.edit) return;
          const { at, text } = r.edit;
          if (at < 0) stored.push(text);
          else if (text === null) stored.splice(at, 1);
          else stored[at] = text;
          os.put(stored, 'midi');
        };
        tx.oncomplete = () => resolve(reply);
        tx.onabort = () => reject(tx.error ?? new Error('IndexedDB transaction aborted'));
      });
    } catch {
      return core(null).reply;
    }
  }

  midiInput() {
    return this.midiAvailable && this.midiInputs.some((i) => i.enabled);
  }

  openDevices() {
    return false;
  }

  statusLine() {
    return '';
  }

  // ---------------------------------------------------------------- state (R-D5, F-15)

  private async loadState() {
    const m = this.m!;
    let blob: Uint8Array | undefined;
    try {
      this.db = await this.connect();
      const v = await this.get<ArrayBuffer | Uint8Array>('current');
      if (v) blob = v instanceof Uint8Array ? v : new Uint8Array(v);
      const dev = await this.get<string[]>('devices');
      if (Array.isArray(dev)) this.enabledIds = dev;
      if (!v) blob = await readLegacyState().catch(() => undefined);
    } catch {
      this.saveFailed = true;  // no IndexedDB: keep running in memory
    }
    const n = blob?.length ?? 0;
    const p = m._malloc(Math.max(1, n));
    if (blob) m.HEAPU8.set(blob, p);
    m._vsx8_load_state(p, n);
    m._free(p);
    this.savedGen = -1;
  }

  // The one connection the page keeps open, so a write can start synchronously (F-15).
  private async connect(): Promise<IDBDatabase> {
    const db = await openDb();
    db.onclose = () => {
      if (this.db === db) this.db = null;
    };
    db.onversionchange = () => {
      db.close();
      if (this.db === db) this.db = null;
    };
    return db;
  }

  private get<T>(key: string): Promise<T | undefined> {
    return new Promise((resolve, reject) => {
      const r = this.db!.transaction(STORE, 'readonly').objectStore(STORE).get(key);
      r.onsuccess = () => resolve(r.result as T | undefined);
      r.onerror = () => reject(r.error);
    });
  }

  // Starts the write at once on the open connection (no await before the transaction), commits it
  // explicitly, and resolves when it has landed. A lost connection is reopened once.
  private put(key: string, value: unknown): Promise<void> {
    const write = (db: IDBDatabase) => {
      const tx = db.transaction(STORE, 'readwrite');  // throws when the connection is closed
      tx.objectStore(STORE).put(value, key);
      const done = new Promise<void>((resolve, reject) => {
        tx.oncomplete = () => resolve();
        tx.onerror = () => reject(tx.error ?? new Error('IndexedDB write failed'));
        tx.onabort = () => reject(tx.error ?? new Error('IndexedDB write aborted'));
      });
      tx.commit?.();
      return done;
    };
    if (this.db) {
      try {
        return write(this.db);
      } catch {
        this.db = null;  // the connection was closed under us
      }
    }
    return this.connect().then((db) => {
      this.db = db;
      return write(db);
    });
  }

  private saveTick() {
    const gen = this.m!._vsx8_model_gen();
    const now = performance.now();
    if (gen !== this.lastGen) {
      if (this.lastGen !== -1 && this.firstUnsavedAt === 0) this.firstUnsavedAt = now;
      this.lastGen = gen;
      this.changeAt = now;
    }
    if (gen === this.savedGen || this.firstUnsavedAt === 0) return;
    // 1 s after the last change, at least every 5 s during continuous changes (F-15)
    if (now - this.changeAt >= 1000 || now - this.firstUnsavedAt >= 5000) void this.save();
  }

  save(): Promise<void> {
    if (!this.m) return Promise.resolve();
    const m = this.m;
    const gen = m._vsx8_model_gen();
    const p = m._vsx8_save_state();
    const blob = m.HEAPU8.slice(p, p + m._vsx8_state_size());
    this.firstUnsavedAt = 0;
    return this.put('current', blob).then(
      () => {
        this.savedGen = gen;
      },
      () => {
        this.saveFailed = true;  // "Changes will not be saved in this browser."
      },
    );
  }

  // ---------------------------------------------------------------- Web MIDI (§5.6, R-M1)

  private async startMidi() {
    if (typeof navigator.requestMIDIAccess !== 'function') {
      this.midiAvailable = false;
      return;
    }
    try {
      this.midiAccess = await navigator.requestMIDIAccess({ sysex: false });
    } catch {
      this.midiAvailable = false;  // unsupported or permission denied
      return;
    }
    this.midiAccess.onstatechange = () => this.refreshMidi();
    this.refreshMidi();
  }

  private refreshMidi() {
    if (!this.midiAccess) return;
    const list: { id: string; name: string; enabled: boolean }[] = [];
    const present = new Set<string>();
    this.midiAccess.inputs.forEach((input) => {
      if (input.state === 'disconnected') return;
      present.add(input.id);
      if (!this.portIndex.has(input.id) && this.portIndex.size < 16) this.portIndex.set(input.id, this.portIndex.size);
      const enabled = this.enabledIds === null || this.enabledIds.includes(input.id);
      list.push({ id: input.id, name: input.name ?? input.id, enabled });
      input.onmidimessage = enabled ? (e) => this.midiIn(input.id, (e as MIDIMessageEvent).data) : null;
    });
    // A MIDI input disappearing acts as CC123 (R-M1).
    for (const old of this.midiInputs) if (old.enabled && !present.has(old.id)) this.allNotesOff();
    this.midiInputs = list;
  }

  private midiIn(id: string, data: Uint8Array | null) {
    const port = this.portIndex.get(id);
    if (port === undefined || !data) return;
    void this.send({ t: 'midi', port, bytes: Array.from(data) });
  }

  private allNotesOff() {
    const ch = (store.view?.perf.midiChannel ?? 1) - 1;
    void this.send({ t: 'midi', port: 0, bytes: [0xb0 | ch, 123, 0] });
  }

  async setMidiInput(id: string, enabled: boolean) {
    const ids = this.midiInputs.filter((i) => (i.id === id ? enabled : i.enabled)).map((i) => i.id);
    this.enabledIds = ids;
    if (!enabled) this.allNotesOff();
    this.refreshMidi();
    try {
      await this.put('devices', ids);
    } catch {
      this.saveFailed = true;
    }
  }

  // ---------------------------------------------------------------- test builds (§10)

  private exposeTest() {
    (window as unknown as Record<string, unknown>).__vsx8Test = {
      rmsDb: () => {
        if (!this.analyser) return -Infinity;
        const buf = new Float32Array(this.analyser.fftSize);
        this.analyser.getFloatTimeDomainData(buf);
        let s = 0;
        for (const x of buf) s += x * x;
        return 10 * Math.log10(s / buf.length + 1e-30);
      },
      audioBlocks: () => this.m!._vsx8_audio_blocks(),
      noAudio: () => this.noAudio,
      send: (msg: Record<string, unknown>) => this.send(msg),
      save: () => this.save(),
      view: () => JSON.parse(JSON.stringify(store.view)),
      lastExport: () => this.lastExport,
      midiPresets: this.midiPresets,
    };
  }
}
