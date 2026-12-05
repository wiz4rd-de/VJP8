// The UI side of the bridge: one interface for the web page (WASM core in the page) and the
// desktop editor (JUCE WebBrowserComponent).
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
  // Writes an export (desktop: save dialog; web: download). Resolves with the name of the file
  // written (desktop: the one chosen in the dialog), the path that could not be written, or null
  // when the dialog was cancelled.
  saveExport(name: string, text: string): Promise<{ name: string } | { error: string } | null>;
  // Opens the device selector (standalone) or returns false.
  openDevices(): boolean;
  // A one-line status for Settings ("Could not save state: ..."), or "".
  statusLine(): string;
}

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
