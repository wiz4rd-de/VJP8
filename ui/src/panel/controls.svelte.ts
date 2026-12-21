// Shared behaviour of the panel controls: value access by binding, sending (coalesced per frame),
// drag maths (R-U1) and the hover tooltip (R-P4).
import { send } from '../bridge';
import type { Binding, Control } from '../layout';
import { store } from '../store.svelte';

export function byteOf(b: Binding): number {
  const v = store.view;
  const h = store.panelHalf;
  if (!v || !h) return 0;
  switch (b.k) {
    case 'byte': return h.b[b.f];
    case 'switch': return h.w[b.f - 24];
    case 'perf':
    case 'perfChoice': return v.perf[b.key];
  }
}

export function textOf(b: Binding): { v: string; e: string } {
  const v = store.view;
  const h = store.panelHalf;
  if (!v || !h) return { v: '', e: '' };
  if (b.k === 'byte') return { v: h.v[b.f], e: h.e[b.f] };
  if (b.k === 'perf') return v.perfText[b.key] ?? { v: String(v.perf[b.key]), e: '' };
  return { v: '', e: '' };
}

// Messages are coalesced per binding and sent once per animation frame, or after 16 ms when no
// frame comes sooner: WebKit can hold the next frame back for 100 ms and more while it is busy
// drawing, and a hidden page gets none (D-126).
const pending = new Map<string, Record<string, unknown>>();
let scheduled = false;
function flush() {
  if (!scheduled) return;
  scheduled = false;
  const msgs = [...pending.values()];
  pending.clear();
  for (const m of msgs) void send(m);
}
export function setByte(b: Binding, value: number) {
  const v = Math.max(0, Math.min(255, Math.round(value)));
  let msg: Record<string, unknown>;
  let key: string;
  if (b.k === 'byte' || b.k === 'switch') {
    msg = { t: 'field', f: b.f, v };
    key = `f${b.f}`;
  } else {
    msg = { t: 'perf', id: b.key, v, panel: true };
    key = `p${b.key}`;
  }
  pending.set(key, msg);
  if (!scheduled) {
    scheduled = true;
    requestAnimationFrame(flush);
    setTimeout(flush, 16);
  }
}
export function flushNow() {
  if (scheduled) flush();
}

// Drags report begin and end gestures to the host (R-S3; the desktop editor maps them to the host
// parameter, the web page ignores them).
export function gesture(b: Binding, on: boolean) {
  if (b.k === 'byte' || b.k === 'switch') void send({ t: 'gesture', f: b.f, on });
  else void send({ t: 'gesture', key: b.key, on });
}

export function sendTyped(b: Binding, text: string) {
  if (b.k === 'byte') void send({ t: 'typed', ctl: b.f, text });
  else if (b.k === 'perf') void send({ t: 'typed', ctl: b.key, text });
}

// VCO-2 RANGE snaps to its 37 semitone positions (§5.2): the centre of each zone of the firmware
// table (R-E3, FW 0418), the footage bytes at the octaves.
export const RANGE_SNAP = [
  0, 11, 17, 23, 29, 35, 41, 47, 53, 59, 65, 71, 85, 97, 103, 109, 115, 121, 127, 133, 139, 145, 151, 157,
  170, 183, 189, 195, 201, 207, 213, 219, 225, 231, 237, 243, 255,
];
export const rangeByte = (s: number) => RANGE_SNAP[Math.max(0, Math.min(36, Math.round(s)))];
// The semitone step of a byte (core/jp/laws.h vco2RangeStep).
export function rangePos(byte: number): number {
  const hi = [7, 93, 179, 255], lo = [0, 74, 160, 246];
  for (let o = 0; o < 4; o++) {
    if (byte > hi[o]) continue;
    if (byte >= lo[o]) return 12 * o;
    return 12 * (o - 1) + 1 + Math.floor((byte - hi[o - 1] - 1) / 6);
  }
  return 36;
}

// The tooltip follows the value while the pointer rests on the control (R-P4).
class Tip {
  source = $state<(() => string) | null>(null);
  x = $state(0);
  y = $state(0);
  get text(): string {
    return this.source ? this.source() : '';
  }
  show(text: string | (() => string), x: number, y: number) {
    this.source = typeof text === 'string' ? () => text : text;
    this.x = x;
    this.y = y;
  }
  hide() {
    this.source = null;
  }
}
export const tip = new Tip();

// The tooltip of a slider or knob: "<legend> <v> = <engine value>" (R-P4).
export function tooltipFor(c: Control): string {
  if (!c.binding) return c.legend;
  if (c.binding.k === 'byte' || c.binding.k === 'perf') {
    const t = textOf(c.binding);
    return `${c.legend} ${t.v} = ${t.e}`;
  }
  return c.legend;
}

// Whether a text field has focus (suspends the keyboard map, R-K2).
export function textFocused(): boolean {
  const a = document.activeElement;
  return !!a && (a.tagName === 'INPUT' || a.tagName === 'TEXTAREA') && (a as HTMLInputElement).type !== 'checkbox';
}
