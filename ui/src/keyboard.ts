// The computer-keyboard map (SPEC §7.7, R-K1, R-K2). Keys are matched by KeyboardEvent.code,
// never by character. This module is pure: it turns key events into actions; the app sends them.

export type KbdAction =
  | { t: 'note'; n: number; on: boolean; v: number }
  | { t: 'pedal'; on: boolean }
  | { t: 'lever'; v: number }
  | { t: 'pad'; on: boolean }
  | { t: 'play'; on: boolean };

export interface KeyLike {
  code: string;
  repeat?: boolean;
  ctrlKey?: boolean;
  metaKey?: boolean;
  altKey?: boolean;
  isComposing?: boolean;
}

// Semitone offset from the base C (MIDI 60 at first) of each mapped key (R-K1).
export const NOTE_KEYS: Record<string, number> = {
  KeyA: 0, KeyW: 1, KeyS: 2, KeyE: 3, KeyD: 4, KeyF: 5, KeyT: 6, KeyG: 7, KeyY: 8, KeyH: 9, KeyU: 10,
  KeyJ: 11, KeyK: 12, KeyO: 13, KeyL: 14, KeyP: 15, Semicolon: 16, Quote: 17,
};
const FUNCTION_KEYS = new Set(['KeyZ', 'KeyX', 'KeyC', 'KeyV', 'Space', 'Digit1', 'Digit2', 'Digit3']);

export class KeyboardMap {
  play: boolean;
  base = 60;
  velocity = 100;
  private held = new Map<string, number>();  // code -> the note played at key-down
  private leverKeys: string[] = [];          // Digit1 / Digit2 held, most recent last
  private pedal = false;
  private pad = false;

  constructor(private emit: (a: KbdAction) => void, play: boolean) {
    this.play = play;
  }

  setPlay(on: boolean) {
    if (!on) this.releaseAll();
    this.play = on;
  }

  // Releases every key the map holds: notes, the pedal, the lever and the pad (R-K2).
  releaseAll() {
    for (const n of this.held.values()) this.emit({ t: 'note', n, on: false, v: 0 });
    this.held.clear();
    if (this.pedal) this.emit({ t: 'pedal', on: false });
    this.pedal = false;
    if (this.leverKeys.length) this.emit({ t: 'lever', v: 0 });
    this.leverKeys = [];
    if (this.pad) this.emit({ t: 'pad', on: false });
    this.pad = false;
  }

  // Returns true when the event is consumed (the caller calls preventDefault).
  keyDown(e: KeyLike, textFocused: boolean): boolean {
    if (textFocused) return false;  // a focused text field suspends the map
    if (e.code === 'Tab') return false;  // never captured
    const modified = !!(e.ctrlKey || e.metaKey || e.altKey);
    if (modified || e.isComposing) return false;  // never play; Alt shortcuts are the app's
    if (e.code === 'KeyM' || e.code === 'F9') {
      if (!e.repeat) {
        this.setPlay(!this.play);
        this.emit({ t: 'play', on: this.play });
      }
      return true;
    }
    if (!this.play) return false;
    if (e.code in NOTE_KEYS) {
      if (!e.repeat && !this.held.has(e.code)) {
        const n = this.base + NOTE_KEYS[e.code];
        if (n <= 127) {
          this.held.set(e.code, n);
          this.emit({ t: 'note', n, on: true, v: this.velocity });
        }
      }
      return true;
    }
    if (!FUNCTION_KEYS.has(e.code)) return false;  // keys 4-8 and the rest: no function
    if (e.repeat) return true;
    switch (e.code) {
      case 'KeyZ': this.base = Math.max(24, this.base - 12); break;
      case 'KeyX': this.base = Math.min(108, this.base + 12); break;
      case 'KeyC': this.velocity = Math.max(1, this.velocity - 20); break;
      case 'KeyV': this.velocity = Math.min(127, this.velocity + 20); break;
      case 'Space':
        if (!this.pedal) {
          this.pedal = true;
          this.emit({ t: 'pedal', on: true });
        }
        break;
      case 'Digit1':
      case 'Digit2':
        this.leverKeys = this.leverKeys.filter((k) => k !== e.code).concat(e.code);
        this.emit({ t: 'lever', v: e.code === 'Digit1' ? -1 : 1 });
        break;
      case 'Digit3':
        if (!this.pad) {
          this.pad = true;
          this.emit({ t: 'pad', on: true });
        }
        break;
    }
    return true;
  }

  keyUp(e: KeyLike, textFocused: boolean): boolean {
    if (textFocused) return false;
    if (e.code in NOTE_KEYS) {
      const n = this.held.get(e.code);
      if (n !== undefined) {
        this.held.delete(e.code);
        this.emit({ t: 'note', n, on: false, v: 0 });  // the note stored at key-down
        return true;
      }
      return this.play;
    }
    switch (e.code) {
      case 'Space':
        if (this.pedal) {
          this.pedal = false;
          this.emit({ t: 'pedal', on: false });
          return true;
        }
        break;
      case 'Digit1':
      case 'Digit2':
        if (this.leverKeys.includes(e.code)) {
          this.leverKeys = this.leverKeys.filter((k) => k !== e.code);
          const last = this.leverKeys[this.leverKeys.length - 1];
          this.emit({ t: 'lever', v: last === undefined ? 0 : last === 'Digit1' ? -1 : 1 });
          return true;
        }
        break;
      case 'Digit3':
        if (this.pad) {
          this.pad = false;
          this.emit({ t: 'pad', on: false });
          return true;
        }
        break;
    }
    return this.play && FUNCTION_KEYS.has(e.code);
  }
}
