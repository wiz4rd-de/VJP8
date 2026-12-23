// The state the UI shows: the core's view (src/bridge.h), merged from complete and partial updates.
export interface HalfView {
  b: number[];
  w: number[];
  v: string[];
  e: string[];
  name: string;
  slot: number;
  edited: boolean;
  manual: boolean;
}
// Control key -> its CC and mode (core/src/bridge.h midiMapJson).
export type MapAssignments = Record<string, { cc: number; mode: 'value' | 'step' | 'onoff' }>;
// MIDI learn (R-M4, core/src/bridge.h): the armed control's key or '', and the last completed learn. `n` counts
// the learns; `lost` is the control that had the CC before, or ''.
export interface MidiLearnView {
  armed: string;
  result: { n: number; control: string; cc: number; mode: 'value' | 'step' | 'onoff'; lost: string } | null;
}
export interface View {
  upper: HalfView;
  lower: HalfView;
  perf: Record<string, number>;
  perfText: Record<string, { v: string; e: string }>;
  settings: Record<string, number>;
  display: { d: string[]; dp: boolean[]; msg: string };
  leds: string;
  names: string[];
  presets: number[][];
  lastPreset: number;
  lever: number;
  pad: boolean;
  pedal: boolean;
  splitLearn: boolean;
  writeArmed: boolean;
  pending: number;
  midiMap: { name: string; map: MapAssignments };  // the active controller map (R-M3)
  midiLearn: MidiLearnView;
}

class Store {
  view = $state<View | null>(null);
  connected = $state(false);
  started = $state(false);   // web: the start card has been dismissed
  panelLit = $state(false);  // web: false before the first gesture (display blank, LEDs off)

  apply(json: string) {
    if (!json) return;
    const msg = JSON.parse(json) as Record<string, unknown>;
    if (msg.t !== 'view') return;
    const { t: _t, full, ...rest } = msg;
    // R-S3: values show only from a complete view; changes before the first one are ignored
    if (full) this.view = rest as unknown as View;
    else if (!this.view) return;
    else this.view = { ...this.view, ...(rest as Partial<View>) };
    this.connected = true;
  }

  get panelHalf(): HalfView | null {
    if (!this.view) return null;
    return this.view.perf.panelMode === 1 ? this.view.upper : this.view.lower;
  }

  led(i: number): boolean {
    if (!this.view || !this.panelLit) return false;
    return this.view.leds[i] === '1';
  }
}

export const store = new Store();
