// Learn mode on the panel (SPEC R-U5): enter() and leave() turn it on and off, and App.svelte then goes back
// to the MIDI window. While it is on, learnGuard catches every gesture before the controls see it, and the
// badges and the status line read this module. Which control is armed and what was learned is the core's (R-M4), never a copy.
import { untrack } from 'svelte';
import { NO_MIDI, host, send } from '../bridge';
import { SECTIONS, type Control } from '../layout';
import { tip } from '../panel/controls.svelte';
import { store } from '../store.svelte';
import { controlKey, controlOfKey } from './controls';

const controls = new Map(SECTIONS.flatMap((s) => s.controls).map((c) => [c.id, c]));
const nameOf = (key: string) => controlOfKey(key)?.aria ?? key;

class Learn {
  active = $state(false);
  private seen = $state(0);       // the count of the last result that is no longer news
  private cleared = $state('');   // the key of the control just cleared, for the status line

  // The key of the armed control, or ''.
  get armed(): string {
    return this.active ? store.view?.midiLearn.armed ?? '' : '';
  }
  // The CC of a control; undefined when it has none.
  ccOf(id: string): number | undefined {
    return store.view?.midiMap.map[controlKey(id)]?.cc;
  }

  enter() {
    if (this.active || !store.view) return;
    this.forget();
    tip.hide();
    this.active = true;
  }
  leave() {
    if (!this.active) return;
    this.active = false;
    tip.hide();
    void send({ t: 'midiLearn', control: '' });  // the core has no time limit of its own
  }
  // Esc: first cancels the armed control, then leaves.
  escape() {
    if (!this.armed) return this.leave();
    this.forget();
    void send({ t: 'midiLearn', control: '' });
  }
  arm(id: string) {
    const control = controlKey(id);
    if (!control) return;
    this.forget();
    void send({ t: 'midiLearn', control });
  }
  clear(id: string) {
    const control = controlKey(id);
    if (!control) return;
    this.forget();
    this.cleared = control;
    void send({ t: 'midiClear', control });
  }
  private forget() {
    this.seen = store.view?.midiLearn.result?.n ?? 0;
    this.cleared = '';
  }

  // The status line; '' outside learn mode.
  get status(): string {
    const v = store.view;
    if (!this.active || !v) return '';
    if (!host().midiInput()) return NO_MIDI;
    if (this.armed) return `${nameOf(this.armed)}: move a control on your MIDI device.`;
    const r = v.midiLearn.result;
    if (r && r.n !== this.seen) {
      const got = `${nameOf(r.control)} learned CC ${r.cc}${r.mode === 'step' ? ' (Step)' : ''}.`;
      return r.lost ? `${got} ${nameOf(r.lost)} lost it.` : got;
    }
    if (this.cleared && !v.midiMap.map[this.cleared]) return `${nameOf(this.cleared)} has no CC.`;
    return 'Choose a control.';
  }
  // The badge that describes a control to assistive technology; undefined when it has none.
  badgeId(id: string): string | undefined {
    return this.active && controlKey(id) ? `cc-${id}` : undefined;
  }
  describe(id: string): string {
    const cc = this.ccOf(id);
    return cc === undefined ? 'no CC' : `CC ${cc}`;
  }
  tooltip(c: Control): string {
    return controlKey(c.id) ? `${c.aria}: ${this.describe(c.id)}` : `${c.aria} cannot be assigned`;
  }
}
export const learn = new Learn();

// Runs f in a control when learn mode starts: ends a drag, a held key or a typed entry in progress.
export function onLearnStart(f: () => void) {
  $effect(() => {
    if (learn.active) untrack(f);
  });
}

const POINTER = ['pointerdown', 'mousedown', 'pointermove', 'click', 'dblclick', 'wheel', 'pointerover', 'pointerenter', 'pointerleave'];
const PANEL_KEYS = ['Enter', 'Delete', 'Backspace', 'Home', 'End', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'];

// The one place that keeps gestures from the controls in learn mode: capture listeners on the panel. The
// MIDI button and the display work as usual. Keys that no control uses pass on to the window, so the
// computer keyboard plays (R-K1), Tab moves the focus and Esc arrives.
export function learnGuard(panel: HTMLElement) {
  let pressed = '';  // the control of the last pointer-down; a drag that began before learn mode arms nothing
  function guard(e: Event) {
    if (e.type === 'pointerdown') pressed = '';  // each press starts anew, also one outside learn mode or beside the controls
    if (!learn.active) return;
    const el = (e.target as Element).closest<HTMLElement>('[data-control]');
    const c = controls.get(el?.dataset.control ?? '');
    if (!el || !c || c.id === 'midi' || c.kind === 'display') {
      if (e.type === 'pointerover' || (e.type === 'pointerleave' && e.target === panel)) tip.hide();
      return;
    }
    if (e instanceof KeyboardEvent) return key(e, c);
    e.stopImmediatePropagation();
    if (e.type === 'pointerover') {
      const p = e as PointerEvent;
      tip.show(() => learn.tooltip(c), p.clientX, p.clientY);
      return;
    }
    e.preventDefault();
    if (e.type === 'pointerdown' && (e as PointerEvent).button === 0) pressed = c.id;
    if (e.type !== 'click') return;
    el.focus({ preventScroll: true });  // Delete then acts on the control clicked
    if (pressed === c.id || (e as MouseEvent).detail === 0) learn.arm(c.id);  // detail 0: assistive technology
    pressed = '';
  }
  function key(e: KeyboardEvent, c: Control) {
    // Space acts like Enter while keyboard play is off; with play on it is the hold pedal (R-K2)
    const space = e.key === ' ' && store.view?.settings.keyboardPlay === 0;
    if (!space && !PANEL_KEYS.includes(e.key)) return;
    e.preventDefault();
    e.stopImmediatePropagation();
    if (e.repeat || e.ctrlKey || e.metaKey || e.altKey) return;
    if (space || e.key === 'Enter') learn.arm(c.id);
    else if (e.key === 'Delete' || e.key === 'Backspace') learn.clear(c.id);
  }
  const types = [...POINTER, 'keydown'];
  for (const t of types) panel.addEventListener(t, guard, { capture: true, passive: false });
  return () => {
    for (const t of types) panel.removeEventListener(t, guard, true);
    learn.leave();  // the panel goes away
  };
}
