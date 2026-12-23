// The panel controls as MIDI targets (SPEC R-M3): the one place that joins the ids of layout.ts with the
// control keys of the core (core/panel/controls.cpp), as the view and the UI messages use them.
import { SECTIONS, type Control } from '../layout';
import type { MapAssignments } from '../store.svelte';

// In the order of BTN (core/panel/panel.h). The TAPE buttons, which follow, are not assignable.
const BUTTON_KEYS = [
  ...['range1', 'range2', 'range3', 'range4', 'up', 'down', 'ud', 'random'].map((s) => `btn_arp_${s}`),
  ...['solo', 'unison', 'poly1', 'poly2'].map((s) => `btn_assign_${s}`),
  'btn_hold_lower', 'btn_hold_upper', 'btn_key_dual', 'btn_key_split', 'btn_key_whole', 'btn_panel_lower', 'btn_panel_upper',
  ...[1, 2, 3, 4, 5, 6, 7, 8].map((n) => `btn_patch${n}`), 'btn_manual',
  ...[...'abcdefgh'].map((p) => `btn_preset_${p}`), 'btn_write', 'btn_tune',
];
// Every other id is its key in camel case, except these.
const OTHER_KEYS: Record<string, string> = { masterTune: 'tune', porta: 'porta_time' };

// The key of a control; '' when it takes no CC (display, LEDs, BANK, SETTINGS, MIDI, TAPE MEMORY).
function keyOf(c: Control): string {
  if (c.btn !== undefined) return BUTTON_KEYS[c.btn] ?? '';
  if (['button', 'display', 'text'].includes(c.kind)) return '';
  return OTHER_KEYS[c.id] ?? c.id.replace(/[A-Z]/g, (ch) => `_${ch.toLowerCase()}`);
}

const controls = SECTIONS.flatMap((s) => s.controls);
const keys = new Map(controls.map((c) => [c.id, keyOf(c)]));
const byKey = new Map(controls.filter((c) => keyOf(c)).map((c) => [keyOf(c), c]));

export const controlKey = (id: string): string => keys.get(id) ?? '';
export const controlOfKey = (key: string): Control | undefined => byKey.get(key);

// The modes a CC on a control can have (R-M3; core/panel/controls.cpp controlHasMode).
export type MidiMode = MapAssignments[string]['mode'];
export function modesOf(c: Control): MidiMode[] {
  if (c.kind !== 'switch' && c.kind !== 'rotary') return ['value'];
  return c.id === 'portaMode' ? ['value', 'step', 'onoff'] : ['value', 'step'];
}
