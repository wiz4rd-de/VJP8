// Keyboard criteria (SPEC §13: they run in Vitest): AC-K1.1, AC-K2.1, AC-K2.2.
import { describe, expect, it } from 'vitest';
import { KeyboardMap, NOTE_KEYS, type KbdAction } from './keyboard';

function rig(play = true) {
  const out: KbdAction[] = [];
  const map = new KeyboardMap((a) => out.push(a), play);
  const down = (code: string, extra: object = {}) => map.keyDown({ code, ...extra }, false);
  const up = (code: string) => map.keyUp({ code }, false);
  return { out, map, down, up };
}

describe('AC-K1.1 the computer-keyboard map', () => {
  it('plays every mapped note from the base C = 60', () => {
    const { out, down, up } = rig();
    const want: Record<string, number> = {
      KeyA: 60, KeyS: 62, KeyD: 64, KeyF: 65, KeyG: 67, KeyH: 69, KeyJ: 71, KeyK: 72, KeyL: 74, Semicolon: 76,
      Quote: 77, KeyW: 61, KeyE: 63, KeyT: 66, KeyY: 68, KeyU: 70, KeyO: 73, KeyP: 75,
    };
    expect(Object.keys(NOTE_KEYS).sort()).toEqual(Object.keys(want).sort());
    for (const [code, n] of Object.entries(want)) {
      expect(down(code)).toBe(true);
      up(code);
      expect(out.splice(0)).toEqual([
        { t: 'note', n, on: true, v: 100 },
        { t: 'note', n, on: false, v: 0 },
      ]);
    }
  });
  it('moves the octave in 12s within 24..108 and never plays above 127', () => {
    const { out, map, down, up } = rig();
    down('KeyZ'); up('KeyZ');
    expect(map.base).toBe(48);
    for (let i = 0; i < 5; i++) { down('KeyZ'); up('KeyZ'); }
    expect(map.base).toBe(24);
    for (let i = 0; i < 10; i++) { down('KeyX'); up('KeyX'); }
    expect(map.base).toBe(108);
    out.splice(0);
    down('KeyL');  // 108 + 14 = 122: plays
    down('KeyP');  // 108 + 15 = 123
    down('Quote'); // 108 + 17 = 125
    expect(out.map((a) => (a as { n: number }).n)).toEqual([122, 123, 125]);
    // at 108, all keys up to F (125) play; there is no key past 127 at this base, so step the base
    // directly: with a base above 110 a key above 127 does not play
    map.base = 120;
    out.splice(0);
    down('KeyK');  // 132: not played
    expect(out).toEqual([]);
  });
  it('changes the velocity by 20, default 100, clamped 1..127', () => {
    const { out, map, down, up } = rig();
    expect(map.velocity).toBe(100);
    down('KeyV'); up('KeyV');
    expect(map.velocity).toBe(120);
    down('KeyV'); up('KeyV');
    expect(map.velocity).toBe(127);
    for (let i = 0; i < 8; i++) { down('KeyC'); up('KeyC'); }
    expect(map.velocity).toBe(1);
    down('KeyA');
    expect(out.at(-1)).toEqual({ t: 'note', n: 60, on: true, v: 1 });
  });
  it('holds the pedal, the lever and the pad', () => {
    const { out, down, up } = rig();
    down('Space'); up('Space');
    down('Digit1'); up('Digit1');
    down('Digit2'); up('Digit2');
    down('Digit3'); up('Digit3');
    expect(out).toEqual([
      { t: 'pedal', on: true }, { t: 'pedal', on: false },
      { t: 'lever', v: -1 }, { t: 'lever', v: 0 },
      { t: 'lever', v: 1 }, { t: 'lever', v: 0 },
      { t: 'pad', on: true }, { t: 'pad', on: false },
    ]);
  });
  it('gives keys 4-8 no function', () => {
    const { out, down } = rig();
    for (const d of ['Digit4', 'Digit5', 'Digit6', 'Digit7', 'Digit8']) expect(down(d)).toBe(false);
    expect(out).toEqual([]);
  });
});

describe('AC-K2.1 keyboard behaviour', () => {
  it('ignores key repeat', () => {
    const { out, down } = rig();
    down('KeyA');
    down('KeyA', { repeat: true });
    down('KeyA');  // already held
    expect(out.length).toBe(1);
  });
  it('releases the original note after an octave change while held', () => {
    const { out, down, up } = rig();
    down('KeyA');
    down('KeyX'); up('KeyX');
    up('KeyA');
    expect(out).toEqual([{ t: 'note', n: 60, on: true, v: 100 }, { t: 'note', n: 60, on: false, v: 0 }]);
  });
  it('releases everything on blur, text focus and play off', () => {
    for (const how of ['blur', 'text', 'off'] as const) {
      const { out, map, down } = rig();
      down('KeyA'); down('KeyS'); down('Space'); down('Digit2'); down('Digit3');
      out.splice(0);
      if (how === 'off') map.setPlay(false);
      else map.releaseAll();  // the app calls it on window blur and when a text field gains focus
      expect(out).toEqual([
        { t: 'note', n: 60, on: false, v: 0 }, { t: 'note', n: 62, on: false, v: 0 },
        { t: 'pedal', on: false }, { t: 'lever', v: 0 }, { t: 'pad', on: false },
      ]);
    }
  });
  it('never plays with Ctrl, Cmd, Alt or Meta, or while composing', () => {
    const { out, down } = rig();
    expect(down('KeyA', { ctrlKey: true })).toBe(false);
    expect(down('KeyA', { metaKey: true })).toBe(false);
    expect(down('KeyA', { altKey: true })).toBe(false);
    expect(down('KeyA', { isComposing: true })).toBe(false);
    expect(out).toEqual([]);
  });
  it('never captures Tab; captures Space as the hold pedal while play is on', () => {
    const { down } = rig();
    expect(down('Tab')).toBe(false);
    expect(down('Space')).toBe(true);
    const off = rig(false);
    expect(off.down('Space')).toBe(false);  // play off: Space activates focused buttons as usual
  });
  it('is suspended entirely while a text field is focused', () => {
    const { out, map } = rig();
    expect(map.keyDown({ code: 'KeyA' }, true)).toBe(false);
    expect(map.keyDown({ code: 'KeyM' }, true)).toBe(false);
    expect(out).toEqual([]);
    expect(map.play).toBe(true);
  });
  it('toggles play with M or F9', () => {
    const { out, map, down } = rig();
    down('KeyM');
    expect(map.play).toBe(false);
    down('KeyA');
    expect(out).toEqual([{ t: 'play', on: false }]);
    down('F9');
    expect(map.play).toBe(true);
  });
});

// AC-K2.2 is a plugin criterion: the plugin's default (play off, §4.5) is set by the core and tested
// with the plugin build in slice 6. This is the map's part: started with play off, as the UI does
// until the core's setting arrives, it plays nothing until M turns play on.
describe('AC-K2.2 (the map part) play off until M', () => {
  it('plays nothing until M turns it on', () => {
    const { out, map, down } = rig(false);
    expect(down('KeyA')).toBe(false);
    expect(out).toEqual([]);
    down('KeyM');
    expect(map.play).toBe(true);
    down('KeyA');
    expect(out.at(-1)).toEqual({ t: 'note', n: 60, on: true, v: 100 });
  });
});
