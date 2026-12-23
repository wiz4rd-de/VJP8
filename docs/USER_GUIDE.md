# VSX-8 user guide

How to play and program VSX-8, the eight-voice virtual-analog synthesizer, in the web page, the standalone app and the plugin: from the first note to your own patches.

> **Is rhythmic ticking in LOW FREQ normal?**
> Yes. In LOW FREQ, VCO-2 runs at about 1 to 8 Hz, far too slow to hear as a pitch. What you hear of it is its sudden jumps: the saw drops once per cycle and the pulse jumps twice, and each jump is a tick. LOW FREQ is meant for modulation: turn **SOURCE MIX** fully to VCO-1 and bring in VCO-2 with **CROSS MOD**. See the [LOW FREQ recipe](#5-vco-2-low-freq-as-a-modulator-and-why-it-ticks).

## Contents

1. [Getting started](#getting-started-one-instrument-three-ways-to-run-it)
2. [How a sound is made](#how-a-sound-is-made-start-bright-take-away-shape-over-time)
3. [The panel, section by section](#the-panel-section-by-section)
4. [Upper and Lower](#upper-and-lower-two-four-voice-synths-in-one-case)
5. [Patches and the bank](#patches-and-the-bank-64-memories-8-presets)
6. [Recipes](#recipes-five-sounds-from-a-blank-patch)
7. [Troubleshooting and questions](#troubleshooting-and-questions)
8. [Reference](#reference)

## The front panel at a glance

```
+--------+-----+-------------+-------+-------------+-----+-----+----------------+-----+-----------+---------+
| master | LFO | VCO         | VCO-1 | VCO-2       | mix | HPF | VCF            | VCA | ENV-1     | ENV-2   |
| VOLUME |     | MODULATOR   |       |             |     |     |                |     |           |         |
| BALANCE|     |             |       |             |     |     |                |     |           |         |
| ARP    |     |             |       |             |     |     |                |     |           |         |
+--------+-----+-------------+-------+-------------+-----+-----+----------------+-----+-----------+---------+
| MASTER TUNE | ARPEGGIO | ASSIGN | HOLD | KEY  | PANEL | PATCH  | PATCH NUMBER | PATCH PRESET   | TAPE   |
| TUNE        |          | MODE   |      | MODE | MODE  | NUMBER | 11-88        | A-H, WRITE     | MEMORY |
|             |          |        |      |      |       | (disp.)| 1-8, MANUAL  | MEMORY PROTECT |        |
+-------------+----------+--------+------+------+-------+--------+--------------+----------------+--------+
| performance box: bend and LFO-pad switches and sliders,    |                       | BANK  SETTINGS     |
| LFO MOD RISE TIME, LFO MODULATION pad, PORTAMENTO, BENDER   |                       |             VSX-8  |
+-------------------------------------------------------------+                       +--------------------+
```

Top row: the synthesizer controls, which form the patch. Middle row: tuning, arpeggio, play modes, the display and the memory buttons. Bottom row: the performance box (bender, LFO pad, portamento) and the BANK and SETTINGS buttons. There is no on-screen piano; you play from the computer keyboard, MIDI or a DAW.

---

## Getting started: one instrument, three ways to run it

The web page, the standalone app and the plugin share one sound engine and one panel, so a patch sounds the same in all three and the patch and bank files move freely between them. Only how you start it and where your work is saved differ. The build steps are in the [README](../README.md).

### Web page

1. Build it once, from the repository (the first step needs the WebAssembly compiler listed in the [README](../README.md)):

   ```sh
   web/build.sh
   npm ci --prefix ui
   npm run build --prefix ui
   npm run web
   ```

2. Open `http://localhost:5173`. If the port is taken: `npm --prefix ui run web -- --port 5180`.
3. The panel appears dark with a card: *Click or press any key to start VSX-8*. That click or key does nothing else. Then audio starts, the browser asks for MIDI access, and the panel lights.

Open the page only from that server (or `npm run preview`): it needs special browser headers. Opened any other way, the panel is replaced by a message saying what is wrong.

MIDI keyboards work in browsers with Web MIDI; in a browser without it, play from the computer keyboard. The [README](../README.md) lists the tested browsers.

Your work is saved in the browser automatically, about 1 s after each change and when the tab is closed or hidden. If the browser cannot store it, a banner says *Changes will not be saved in this browser.*

### Standalone app

Built by the desktop CMake build into `build/plugin/VSX8_artefacts/Release/Standalone/`.

- Choose audio output, sample rate, buffer size and MIDI inputs with **SETTINGS** → *Audio/MIDI devices…*. By default it uses the system output and every MIDI input.
- MIDI plays from the moment it starts. Without an audio device it stays silent, but everything else works.
- Everything is saved automatically: 1 s after the last change, at least every 5 s while you keep changing things, and on quit. The file is `state.bin` in `~/Library/Application Support/VSX-8/` (Windows `%APPDATA%\VSX-8\`, Linux `~/.config/VSX-8/`). A copy of the bank, `bank.vsx8bank`, is written beside it for you; VSX-8 never reads it back.
- The window reopens at its last size. Resize it freely, or set a zoom in Settings.

### Plugin in a DAW

VST3 on macOS, Windows and Linux; AU on macOS. The build copies them into your plug-in folders. Load VSX-8 as an instrument on a MIDI track.

- **The computer keyboard is off in the plugin.** Click the panel and press `M` (or `F9`) to play from it.
- Each instance saves its complete state (bank, sounds, settings) inside the DAW project.
- **Automation:** 98 parameters. "Upper …" and "Lower …" for every patch control (for example *Upper VCF cutoff*), plus 22 performance parameters: key mode, assign mode, both holds, the arpeggio, portamento, bender and LFO-pad settings, balance and master tune. Lower parameters have no audible effect in WHOLE.
- **Programs:** 64, one per patch memory, named after it. Choosing a program loads that memory into the half you are editing.
- Closing the plugin window releases computer-keyboard notes and the pad and centres the bender; the sound keeps running.

### Playing with the computer keyboard

Two rows of letter keys form a piano octave and a half. Keys are matched by their position, so on a French or German layout use the keys in the same places. The `A` key is middle C (C4, MIDI note 60).

```
   W    E         T    Y    U         O    P
   C#   D#        F#   G#   A#        C#   D#
A    S    D    F    G    H    J    K    L    ;    '
C4   D    E    F    G    A    B    C5   D    E    F
```

| Keys | Function |
| --- | --- |
| `Z` / `X` | Octave down / up |
| `C` / `V` | Velocity −20 / +20 |
| `Space` (hold) | Hold pedal |
| `1` / `2` (hold) | Bender fully left / right |
| `3` (hold) | LFO pad |
| `M` or `F9` | Keyboard play on / off |

- **Octaves:** `Z` and `X` move the whole map by an octave, from C1 up to C8. A note you are holding is still released correctly after an octave change.
- **Velocity** (`C`/`V`, default 100) matters only when *Velocity → VCA* is on in Settings. VSX-8 otherwise ignores how hard you play, like the original circuit.
- **Hold pedal:** hold `Space` as you would a sustain pedal. While keyboard play is on, Space is the pedal, so press `Enter` to activate a focused button.
- **Bender and pad:** `1` and `2` push the bender fully left or right while held; `3` holds the LFO pad (vibrato or wah, see [performance box](#performance-box-bottom-left)). Keys 4 to 8 do nothing.
- **Keyboard play on/off:** `M` or `F9`. On by default in the web page and the standalone, off in the plugin.
- Notes do not play while Ctrl, Cmd, Alt or Option is held, while a text field has focus, or when the VSX-8 window does not have focus. Holding a key down never repeats the note. Switching windows releases every key.

### Playing with a MIDI keyboard

- **Connect:** standalone, every MIDI input is on by default (change it in *Audio/MIDI devices…*); web page, tick the inputs in **SETTINGS**; plugin, the DAW sends the track's MIDI.
- **Channel:** omni is on by default, so any channel plays. To listen to one channel only, turn omni off and set the receive channel in Settings.
- **What it understands:** notes from MIDI 24 up (lower notes are ignored), pitch bend (the bender), the modulation wheel (pressed past halfway, it holds the LFO pad; it is an on/off switch, not a gradual control), the sustain pedal (the hold pedal), program changes and the control changes in the [MIDI table](#midi-control-changes). VSX-8 sends no MIDI.
- Control changes edit the half shown on the panel, like your mouse does.

---

## How a sound is made: start bright, take away, shape over time

VSX-8 is a subtractive synthesizer. Two oscillators make a buzzy tone full of harmonics; a filter takes some of them away; an amplifier opens and closes with each note. Everything else on the panel either picks the raw tone or moves one of those three stages automatically.

```
 VCO-1  (triangle, saw, pulse, square) ---\
   ^ |                                     \
   | | SYNC: VCO-1 restarts VCO-2           >-- SOURCE MIX --> HPF --> VCF --> VCA --> OUTPUT
   | v                                     /    (crossfade)  (cuts  (cuts   (loud-  (balance,
 VCO-2  (sine, saw, pulse, noise) --------/                  lows)  highs,  ness)   volume)
   CROSS MOD: VCO-2 bends VCO-1's pitch                               RES)
                                                                       ^       ^
 Modulation (moves the stages above):                                  |       |
   pitch, pulse width <- LFO, ENV-1, pad, bender                       |       |
   VCF cutoff         <- ENV-1 or ENV-2, LFO, key, pad, bender --------+       |
   VCA level          <- ENV-2, LFO -------------------------------------------+
```

One voice. Each of the eight voices has this whole chain. The LFO and the noise are shared by the four voices of a half (more in [Upper and Lower](#upper-and-lower-two-four-voice-synths-in-one-case)).

### The three stages

- **Oscillators (VCO-1, VCO-2)** make the raw tone. The waveform decides its colour: a saw is bright and full, a square hollow, a triangle or sine soft. Two oscillators slightly out of tune with each other beat slowly and sound thick.
- **Filters (HPF, VCF)** remove part of the tone. The VCF is the important one: it lets the lows through and cuts the highs above its cutoff. Low cutoff = dark and muffled, high = bright. Resonance (RES) emphasises the frequencies right at the cutoff, which makes the sound nasal or ringing. The HPF does the opposite, gently: it thins out the bass.
- **Amplifier (VCA)** sets the loudness. ENV-2 opens it when a key goes down and closes it after the key comes up, so ENV-2 decides whether a note is a pluck, an organ tone or a slow swell.

### The modulators: controls that move other controls

| Source | What it is | What it can move, and with which control |
| --- | --- | --- |
| LFO | A slow repeating wave, 0.034 to 30 Hz. One per half. | Pitch (**VCO MODULATOR LFO MOD**): vibrato. Pulse width (PWM mode LFO). Cutoff (**VCF LFO MOD**): wah. Level (**VCA LFO MOD**): tremolo. |
| ENV-1 | A shape that runs once per note: attack, decay, sustain, release. | Pitch (**VCO MODULATOR ENV MOD**). Pulse width (PWM mode ENV-1). Cutoff, when the VCF's envelope switch is on ENV-1. Never the loudness. |
| ENV-2 | A second envelope of the same kind. | Loudness, always. Cutoff, when the VCF's envelope switch is on ENV-2. |
| VCO-2 | The second oscillator, used as a modulator. | VCO-1's pitch (**CROSS MOD**), from bell tones at audio rate to wobbles in LOW FREQ. |
| Key | Which key you play. | Cutoff (**VCF KEY FOLLOW**). Envelope speed (**ENV KEY FOLLOW**). |
| Pad | The LFO MODULATION pad: LFO applied only while you hold it. | Pitch of both VCOs and cutoff, set in the performance box. |
| Bender | The spring-loaded lever, or your pitch wheel. | Pitch of VCO-1 and/or VCO-2, and cutoff, set in the performance box. |

### Envelopes

```
 level
  max |   /\
      |  /  \  D
      | / A  \________________  S (a level, held while the key is down)
      |/                      \
      |                        \  R
    0 +-------------------------\______
      ^ key down               ^ key up
```

Both envelopes have the same four sliders. A, D and R are times; S is a level. An organ is A 0, S 10 and R short; a pluck is A 0, a short D and S 0; a pad is a slow A and a long R.

**Reading the panel.** Hover a slider or knob and its tooltip shows the legend, the panel value (0.0 to 10.0) and what it means to the engine, for example *CUTOFF FREQ 4.0 = 442 Hz* or *A 5.0 = 355 ms*. This guide uses the same 0.0 to 10.0 numbers. Double-click any slider or knob to type a value. As on the original, the depth controls (LFO MOD, ENV MOD, PULSE WIDTH MOD, CROSS MOD, HPF, RES and KEY FOLLOW) do very little in the first part of their travel and come in smoothly around 1.0 to 1.2: their control transistors need about 0.6 V before much current flows. SOURCE MIX does the same at either end, over about the first 0.8. VCA LEVEL acts over its whole travel. The tooltip shows the exact value.

**What belongs to a patch.** Everything in the top row except the leftmost box (volume, balance, arpeggio rate and clock). The buttons of the middle row and the whole performance box are performance settings: they are saved, but not with a patch.

---

## The panel, section by section

In panel order, left to right. The middle-row buttons are covered in [Upper and Lower](#upper-and-lower-two-four-voice-synths-in-one-case) and [Patches and the bank](#patches-and-the-bank-64-memories-8-presets).

### Master box (far left, no legend)

Performance controls, not part of a patch.

| Control | Range | What you hear |
| --- | --- | --- |
| **VOLUME** | 0 to 10 | Overall output level. Eight voices at full level can clip; this is the remedy. |
| **BALANCE** | LOWER … UPPER | In SPLIT and DUAL: the level of the Lower half against the Upper half. In the centre both play at full level. No effect in WHOLE. |
| **ARPEGGIO RATE** | 1 to 20 steps/s | Arpeggio speed with the internal clock (5.0 ≈ 4.5 steps/s). |
| **INT/EXT** | INT, EXT | Arpeggio clock: the rate slider (INT) or incoming MIDI clock (EXT). |

### LFO: the low-frequency oscillator

A slow wave that does nothing by itself; you hear it through the LFO MOD controls of the other sections. Its two LEDs (LOWER, UPPER) blink with each half's LFO.

| Control | Range | What you hear |
| --- | --- | --- |
| **RATE** | 0.034 to 30 Hz | Speed of the wobble. 4.0 ≈ 0.5 Hz (slow sweep), 7.0 ≈ 3.9 Hz, 7.5 ≈ 5.5 Hz (typical vibrato). |
| **DELAY TIME** | 0.7 ms to 4 s | When you start playing after silence, the LFO's effect fades in over this time, barely audible for its first tenth: delayed vibrato. Most of the range is at the top of the slider: 5.0 ≈ 0.13 s, 7.5 ≈ 0.63 s, 9.0 ≈ 1.8 s. It acts on the VCO, VCF and VCA LFO MOD controls, not on pulse width or the pad. Notes played while others are still held do not restart it. |
| **WAVE FORM** | sine, saw, square, RANDOM | Sine: a smooth wobble. Saw: a falling ramp that jumps back up. Square: flips between two values, a trill. RANDOM: a new random value every cycle, a stepped burble. |

### VCO MODULATOR: movement of pitch and pulse width

| Control | Range | What you hear |
| --- | --- | --- |
| **LFO MOD** | up to ±1 octave | Vibrato depth. Very little below about 1.2 (about ±4 cents there), and it grows slowly: 1.5 ≈ ±9 cents. Useful values: 2.0 ≈ ±21 cents, 2.2 ≈ ±26 cents, 3.0 ≈ ±53 cents, 5.0 ≈ ±150 cents. |
| **ENV MOD** | up to 3 octaves | ENV-1 pushes the pitch up (down with POLARITY inverted). With a short decay: a zap or a blip at the start of each note. With sustain above 0, the pitch stays raised while you hold the key. Below 0.7 it barely moves the pitch (about 0.05 octave there); 5.0 is about 1.4 octaves. |
| **VCO-1 / BOTH / VCO-2** | switch | Which oscillators LFO MOD and ENV MOD act on. VCO-2 only, with SYNC on, gives the classic sync sweep. |
| **PULSE WIDTH MOD** | 0 to 10 | Width of the PULSE waveform of either VCO. 0 is a square (hollow); towards 10 the pulse gets thinner, more nasal and quieter. It has no effect on saw, triangle, sine or VCO-1's SQUARE. |
| **LFO / MANUAL / ENV-1** | switch | What sets the width. MANUAL: fixed at the slider. LFO: swings between square and the slider's width at the LFO rate, a shimmering, chorus-like movement. ENV-1: follows ENV-1 on every note. |

### VCO-1: the first oscillator

| Control | Range | What you hear |
| --- | --- | --- |
| **CROSS MOD** | 0 to 10 | VCO-2's wave bends VCO-1's pitch at VCO-2's speed: a sine (or NOISE) up and down around the note, a saw or pulse only upward, because those waves run from 0 V to +10 V. At audio speed: metallic, bell-like, clangorous tones. With VCO-2 in LOW FREQ: a wobble or trill. Very little happens below 1.2; at 5.0 a saw or pulse reaches 3 octaves above the note (a sine ±1.5 octaves), at 10 about 7 octaves (a sine ±3.5). |
| **RANGE** | 16′, 8′, 4′, 2′ | Octave. 8′ is concert pitch (the A above middle C is 440 Hz); 16′ is an octave lower, 4′ and 2′ one and two higher. |
| **WAVEFORM** | triangle, saw, pulse, square | Triangle: soft and flute-like. Saw: bright and full, for brass, strings and bass. Pulse: width set by PULSE WIDTH MOD. Square: hollow, fixed width. |

### VCO-2: the second oscillator

| Control | Range | What you hear |
| --- | --- | --- |
| **SYNC** | OFF, ON | ON: VCO-1 restarts VCO-2 on each of its cycles. VCO-2 then plays at VCO-1's pitch, and changing VCO-2's own pitch changes its tone instead, from hollow to tearing and vocal. You hear it only with SOURCE MIX towards VCO-2. |
| **NORMAL / LOW FREQ** | switch | LOW FREQ: VCO-2 ignores the keyboard and runs at about 1 to 8 Hz, a second LFO for CROSS MOD. If it is in the mix you hear it as ticking (see the [recipe](#5-vco-2-low-freq-as-a-modulator-and-why-it-ticks)). |
| **RANGE** | −12 to +24 semitones | Transposes VCO-2 in semitone steps: −12 is 16′, 0 is 8′, +12 is 4′, +24 is 2′. +7 is a fifth up, +12 an octave. On the knob, the semitone positions sit closer together than the four octave positions. In LOW FREQ it sets the speed: about 1 Hz at −12, 2 Hz at 0, 4 Hz at +12, 8 Hz at +24. |
| **FINE TUNE** | ±50 cents | Detunes VCO-2 against VCO-1. A few cents give a slow beating and a thick, chorused sound; 10 to 20 cents sound wider and more sour. |
| **WAVEFORM** | sine, saw, pulse, NOISE | Sine: pure, good for adding a clean octave or sub. NOISE: hiss for wind, breath and percussion; the four voices of a half share one noise source. NOISE is noise in LOW FREQ too. |

### SOURCE MIX (the knob between VCO-2 and HPF)

Crossfades between the oscillators: fully left (0) VCO-1 only, fully right (10) VCO-2 only, centre both equally. The loudness stays nearly the same on the way: at the centre each oscillator plays at about 68 %, which together sounds about as loud as one alone. Each oscillator stays silent for about the first 0.8 of travel from the other one's end. VCO-2 keeps running and keeps modulating (sync, cross mod) even when it is mixed out.

### HPF: high-pass filter

**CUTOFF FREQ**, 8 Hz at 0 to 4 kHz at 10, gentle (6 dB per octave). It removes bass and makes the sound thinner. Very little changes below 1.0 (23 Hz there); from about 1.2 the scale is nearly linear: 2.0 ≈ 390 Hz, 2.5 ≈ 620 Hz, 5.0 ≈ 1.7 kHz, 7.5 ≈ 2.9 kHz. Useful to keep pads and strings out of the bass's way.

### VCF: the low-pass filter

| Control | Range | What you hear |
| --- | --- | --- |
| **CUTOFF FREQ** | 37 Hz to 18.4 kHz | The main tone control: low is dark and muffled, high is bright. About 0.9 octave per step: 2.5 ≈ 175 Hz, 4.0 = 442 Hz, 5.0 ≈ 833 Hz, 7.0 ≈ 2.9 kHz. |
| **RES** | 0 to 10 | Emphasis at the cutoff: from smooth, to nasal, to ringing and whistling. It never turns into a sine-wave whistle of its own, by design. At very low cutoffs its effect mostly disappears, and high settings thin the bass a little. |
| **SLOPE** | −12, −24 dB/OCT | −24: steep, round and dark. −12: gentler, brighter and buzzier. |
| **ENV MOD** | up to 6 octaves | How far the selected envelope opens the filter. From a low cutoff this is the "wow" of a brass note or the snap of a pluck. At 0, the envelope does nothing to the filter. |
| **ENV-1 / ENV-2** | switch | Which envelope moves the filter. ENV-2: the brightness follows the loudness. ENV-1: a separate shape, which can also be inverted. |
| **LFO MOD** | up to ±3 octaves | The LFO sweeps the cutoff: wah, wobble, slow breathing. Delayed by the LFO's DELAY TIME. |
| **KEY FOLLOW** | 0 to 140 % | How much the cutoff rises with the note, centred on middle C. At 7.5 the filter follows the keyboard exactly (100 %), as the original is calibrated. At 0 high notes get duller and low notes brighter. |

### VCA: the amplifier

| Control | Range | What you hear |
| --- | --- | --- |
| **LEVEL** | 0 to 10 | The voice's volume, shaped by ENV-2. It acts over the whole travel: 5.0 is about −6 dB, and even 0 leaves about 1 % (−40 dB), as the original's circuit does. |
| **LFO MOD** | 0, 1, 2, 3 | Tremolo over the whole LFO cycle: at 1 the level swings between 96 % and 77 %, at 2 between 91 % and 47 %, at 3 between 82 % and silence. Switching it on also lowers the average level (to 86 %, 69 %, 41 %), even before DELAY TIME has let the LFO in. |

### ENV-1: modulation envelope

| Control | Range | What you hear |
| --- | --- | --- |
| **A** | 1 ms to 6 s | Attack: time to rise when the key goes down. 3.0 ≈ 90 ms, 5.0 ≈ 0.35 s, 7.0 ≈ 1.0 s. |
| **D** | 1 ms to 12 s | Decay: time to fall to the sustain level. 2.0 ≈ 45 ms, 3.0 ≈ 130 ms, 5.0 ≈ 0.57 s, 7.5 ≈ 2.2 s. |
| **S** | 0 to 100 % | Sustain: the level held while the key stays down. |
| **R** | 1 ms to 12 s | Release: time to fall to zero after the key comes up. Same scale as D. |
| **KEY FOLLOW** | OFF, ON | ON: higher notes run the envelope faster, down to half the time at the top, like a real string or piano. |
| **POLARITY** | normal, inverted | Inverted flips ENV-1 for everything it drives: the filter closes on the attack instead of opening, the pitch dips instead of rising. |

ENV-1 never controls loudness. It only does something through VCO MODULATOR ENV MOD, PWM mode ENV-1, or the VCF when its switch is on ENV-1.

### ENV-2: loudness envelope

The same **A**, **D**, **S**, **R** sliders and **KEY FOLLOW** switch as ENV-1. ENV-2 always shapes the VCA, so it decides how each note starts, holds and ends. It also drives the filter when the VCF's switch is on ENV-2. With A, D and S all at 0, a note is a 1 ms click.

### MASTER TUNE and TUNE (middle row, left)

MASTER TUNE shifts the whole instrument by up to ±50 cents. TUNE re-runs the automatic tuning described under [TUNE](#tune).

### Performance box (bottom left)

Playing aids, not part of a patch. The defaults give a bender of ±2 semitones on both VCOs and a light vibrato on the pad.

| Control | Range | What you hear |
| --- | --- | --- |
| **VCO-1 BEND**, **VCO-2 BEND**, **VCF BEND** | OFF, ON each | What the bender moves. Default: both VCOs on, VCF off. Bending only VCO-2 detunes it against VCO-1. |
| **BEND VCO** | up to ±15 semitones | Pitch-bend range. Default 1.3 = ±2 semitones. |
| **BEND VCF** | up to ±3 octaves | How far the bender moves the cutoff (with VCF BEND on). |
| **VCO MOD**, **VCF MOD** | OFF, ON each | What the pad moves: the pitch of both VCOs and/or the cutoff. Default: VCO on, VCF off. |
| **LFO MOD VCO** | up to ±1 octave | Pad vibrato depth. Default 0.3 ≈ ±38 cents. |
| **LFO MOD VCF** | up to ±3 octaves | Pad wah depth (with VCF MOD on). |
| **LFO MOD RISE TIME** | 22 ms to 3.3 s | The pad's effect fades in over about this time after you press it. Most of the range is in the upper half of the knob: 5.0 ≈ 0.5 s, 7.5 ≈ 1.3 s. |
| **LFO MODULATION** | pad | Hold it with the mouse, key `3`, `Enter` when it has focus, or the mod wheel past halfway. It uses the LFO of each half at full depth and ignores DELAY TIME. |
| **PORTAMENTO** | 2 ms to 1.5 s | Glide time between notes. 4.0 ≈ 30 ms, 5.0 ≈ 55 ms, 6.0 ≈ 0.1 s. |
| **UPPER ONLY / OFF / ON** | switch | Whether notes glide: on the Upper half's voices only, never (default), or always. |
| **BENDER** | lever | Drag sideways; it springs back to centre when you let go. Keys `1` and `2` and the pitch wheel move it too. |

---

## Upper and Lower: two four-voice synths in one case

VSX-8's eight voices are two halves. **Upper** is voices 1 to 4, **Lower** voices 5 to 8. Each half has its own patch (its edit buffer), its own LFO and its own noise source. The key mode decides how the keyboard reaches them.

### KEY MODE: WHOLE, SPLIT, DUAL

```
WHOLE  |<---------- whole keyboard: Upper patch on all 8 voices ---------->|

SPLIT  |<-- Lower patch, voices 5-8 -->|<-- Upper patch, voices 1-4 ------>|
                                       ^ split point (default C4, MIDI 60)

DUAL   |<---------- every key: Upper patch, voices 1-4 ------------------->|
       |<---------- and Lower patch, voices 5-8, layered ----------------->|
```

- **WHOLE** (the default): one sound, eight-note polyphony. The display's LOWER pair is blank, PANEL MODE LOWER is greyed out (*Not available in WHOLE*) and BALANCE does nothing. The Lower patch is kept and comes back when you leave WHOLE.
- **SPLIT**: bass on the left hand, another sound on the right, four voices each. The split point is the lowest note of the Upper half; by default C4 (MIDI 60), so on the computer keyboard everything from `A` up is Upper. Press `Z` to reach the Lower half.
- **DUAL**: every key plays both sounds at once, four-note polyphony. Set their mix with BALANCE.

Changing the key mode stops what is sounding: every note is released, and keys still held stay silent until you press them again. HOLD and the arpeggio keep their settings. Patch presets also change the key mode.

The output can also be split: *Output routing SPLIT* in Settings sends Lower to the left channel and Upper to the right.

### PANEL MODE: LOWER, UPPER

Which half you are editing. The synthesizer controls always show that half's patch, and PATCH NUMBER, MANUAL, WRITE, MIDI control changes and program changes act on it. It does not change the sound. In WHOLE it is always UPPER; patch presets set it to UPPER too.

### Setting the split point

1. `Shift`+click **SPLIT** (or `Shift`+`Enter` with it focused). The display shows `SP` and the SPLIT LED blinks. This works in any key mode.
2. Play the note that should become the lowest Upper note, between C#2 and C7 (MIDI 37 to 96). It does not sound; it becomes the split point. Notes outside that range play as usual and learning continues.

Shift+click SPLIT again, or touch any other control, to stop without a change. You can also type the split point as a number (37 to 96) in Settings, where it is shown as a note name, for example *C4 (60)*.

### ASSIGN MODE: how keys get voices

| Mode | What it does | Good for |
| --- | --- | --- |
| **SOLO** | One voice (one per half in SPLIT and DUAL), monophonic, with low-note priority: a lower key takes over at once, a higher key does nothing while you hold a lower one. When you release the sounding key, the lowest key you still hold takes over. Pitch changes never restart the envelopes (legato). | Bass, leads, glides with portamento. |
| **UNISON** | The voices of the half play your keys in groups of 1, 2, 4 or 8. In WHOLE one key plays all 8 voices, two keys 4 each, three or four keys 2 each (with three, two voices stay silent), five to eight keys one each. In SPLIT and DUAL a half has 4 voices: one key plays all 4, two keys 2 each, three or four keys one each. Releasing a key silences its group. Slight differences between voices make it huge and thick. | Fat basses and leads. |
| **POLY 1** | Normal polyphony (the default). A new note takes the voice you released longest ago and lets other release tails ring; a repeated key reuses its own voice. | Pads, chords with long releases. |
| **POLY 2** | New notes always start from the highest voice that is free. A repeated note or chord reuses the same voices and cuts only their own release; other tails keep ringing. The notes of a chord land on the voices in pitch order. | Fast chord changes, the arpeggio. |

In POLY 1, POLY 2 and UNISON, a key you press while every voice already has a key held down does not steal a note: it sounds as soon as you release another key, if you are still holding it.

The assign mode applies to both halves, is not stored in patches, and changing it releases what is sounding.

### HOLD and the hold pedal

- **HOLD LOWER, HOLD UPPER** are toggles. While a half is held, notes keep sounding after you lift your fingers. In WHOLE and DUAL either button holds everything; in SPLIT each button holds its own half.
- In POLY 1, new notes take the held voices in the order you lifted their keys, so you can keep layering. In POLY 2, a new note replaces a held one, starting with the first one you played; only keys you hold down together add up. In UNISON, when every voice already has its own key (8 keys in WHOLE, 4 in SPLIT and DUAL), a new key takes the group of the held key you lifted first. In SOLO and UNISON, the first key you press after lifting all fingers replaces the held notes. With the arpeggio, the assign mode decides what a new key does to the held pattern: in POLY 2 it replaces one note, starting with the first one you played; in POLY 1 it is added until the pattern is full, and after that it replaces the note whose key you lifted first; in SOLO and UNISON it is added until the pattern is full, and after that it replaces the note whose key you lifted first, but the first key you press after lifting all fingers replaces the whole pattern. Pressing a key of the pattern again while you hold another one down does not add its note a second time.
- Turning HOLD off releases every note whose key is up.
- **Hold pedal**: `Space` or your sustain pedal (CC64). In WHOLE and DUAL it holds everything; in SPLIT only the Lower half, so the right hand stays dry. Releasing the pedal also switches off the HOLD buttons of the halves it controls.

### ARPEGGIO

1. Click a **MODE** button: **UP**, **DOWN**, **U&D** (up then down, without repeating the top and bottom notes) or **RANDOM**. Turning the arpeggio on this way also sets the assign mode to POLY 2. Click the lit button to turn it off; click another to change direction without losing the notes.
2. Choose **RANGE** 1 to 4: how many octaves the pattern climbs (4 at first start). The octaves stop at the top key: a note shifted above the keyboard's top C (C7) is not played.
3. Hold a chord. The notes play one at a time, in the order you played the keys; the notes of a chord go in pitch order. A key that replaces a released one takes its place in the pattern. The pattern holds up to 8 notes in WHOLE and up to 4 in SPLIT and DUAL. This is the order in POLY 2, which turning the arpeggio on selects. If you change the assign mode afterwards: in POLY 1, keys played one at a time are listed newest first; in UNISON and SOLO, the notes keep the order in which you pressed the keys, and under HOLD the first key after lifting all fingers replaces the whole pattern. Each note sounds until the next step, on its own voice, so the release tails overlap and the envelopes decide how plucky it is.
4. Set the speed with **ARPEGGIO RATE** (1 to 20 steps per second). The internal clock keeps running when you let go, so a new pattern starts on its next tick. Or switch **INT/EXT** to EXT to follow MIDI clock: one step per 16th note by default (8th and 8th triplet in Settings). In EXT with no clock arriving, nothing plays. The plugin follows MIDI clock it receives, not the DAW's transport.

Which keys arpeggiate: in WHOLE all of them; in SPLIT only the Lower half, so you can arpeggiate with the left hand and play a lead on top; in DUAL both halves step together. Add HOLD or the pedal to let the pattern run on its own. Turning the arpeggio on or off releases what is sounding.

### Portamento

Notes slide into each other instead of jumping. Set the time with the **PORTAMENTO** knob and switch it on with **UPPER ONLY / OFF / ON**; it is **OFF by default**, so the knob alone does nothing. UPPER ONLY glides voices 1 to 4 only; in WHOLE that makes half the voices glide while the other half jump. It is most natural with SOLO or UNISON. From MIDI: CC5 sets the time, CC65 switches it on or off.

---

## Patches and the bank: 64 memories, 8 presets

A **patch** is one sound: the 24 sliders and knobs and 14 switches of the top row (without the master box), plus a name of up to 12 characters. Assign mode, key mode, hold, arpeggio, portamento, bender, pad, balance, volume and tuning are not in a patch; they stay as you set them and are saved with VSX-8's state. If a sound needs UNISON, you set UNISON.

Each half plays its **edit buffer**: a working copy of a patch. Editing changes only the copy until you WRITE it to a memory.

### Selecting a patch: PATCH NUMBER 11–88

The 64 memories are numbered 11 to 88: a bank digit 1–8 and a number 1–8. 11 is the first, 18 the eighth, 21 the ninth, 88 the last.

- Press two PATCH NUMBER buttons within 5 s, for example **2** then **7** for 27. After the first press its LED lights and the display shows `2-`. From the keyboard: `Alt`+`2`, `Alt`+`7` (Option on a Mac).
- Also by MIDI program change 0 to 63, a DAW program, or a double-click on the number in the bank manager.
- The patch loads into the half shown by PANEL MODE. Notes already sounding change over smoothly (about 10 ms; the envelope times change at once), without restarting.

### EDITED: the two dots

As soon as any control of a half's patch changes (by mouse, MIDI control change or DAW automation), both decimal points of that half's display pair light: `2.7.`. There is no undo; **select the same memory again to throw your edits away**.

### MANUAL

MANUAL marks the half as "not a stored memory": the display shows `--`, the dots go out, and the MANUAL LED lights. The sound does not change. (On this panel the controls always show the sound you hear, so there is nothing to load.) Loading a single patch file, or dragging a patch onto the edit buffer in the bank manager, also leaves the half in Manual. Selecting a memory or preset, or writing, ends it. MANUAL does not reset the sound to a blank one; for that, select an empty memory (see [Recipes](#recipes-five-sounds-from-a-blank-patch)).

### WRITE: saving your sound

1. Turn memory protect off (bank manager or Settings). It is **on by default**; with it on, WRITE shows `Pr` and stores nothing.
2. Press **WRITE** (or `Alt`+`W`). WRITE and all PATCH NUMBER and PATCH PRESET LEDs blink.
3. Press two PATCH NUMBER buttons for the target memory, for example 2 then 1. The patch and its name are stored, the display shows `ok`, and the half now belongs to that memory with the dots off.

Instead of two numbers you can press a PATCH PRESET letter: the preset then stores the current key mode and the memory number of each half. Press WRITE again, or touch any other control, to cancel. Playing notes, MIDI and opening the bank manager do not cancel.

**Naming:** a write copies the edit buffer's name. To name a new sound, write it, then rename that memory in the bank manager; the half playing it takes the new name. Names take letters, digits, spaces and plain punctuation; any other character becomes `?`.

### PATCH PRESET A–H

One press recalls a whole setup: a key mode, a patch for Lower and a patch for Upper. Panel mode returns to UPPER. The preset's LED stays lit as long as nothing differs from it. A preset stores memory numbers, not sounds, so if you overwrite memory 12, every preset using 12 gets the new sound. MIDI program changes 64 to 71 recall A to H.

**Default memories**

| Memory | Name |
| --- | --- |
| 11 | INIT (the blank starting sound) |
| 12 | BRASS |
| 13 | STRINGS |
| 14 | PAD |
| 15 | BASS |
| 16 | SYNC LEAD (sync on, ENV-1 sweeping VCO-2) |
| 17 | XMOD BELL (cross mod) |
| 18 | SWEEP |
| 21–88 | INIT |

**Default presets**

| Preset | Key mode | Lower | Upper |
| --- | --- | --- | --- |
| A | WHOLE | 11 | 12 BRASS |
| B | WHOLE | 11 | 13 STRINGS |
| C | WHOLE | 11 | 14 PAD |
| D | SPLIT | 15 BASS | 12 BRASS |
| E | DUAL | 13 STRINGS | 14 PAD |
| F | SPLIT | 15 BASS | 16 SYNC LEAD |
| G | DUAL | 12 BRASS | 13 STRINGS |
| H | WHOLE | 11 | 11 INIT |

### Memory protect

On by default; the MEMORY PROTECT LED shows it. Toggle it in the bank manager or in Settings. It blocks writing, renaming, dragging patches onto memories and loading bank files; each blocked action shows `Pr`. Edit buffers are never protected, so you can always play and edit.

### The bank manager

Open it with **BANK** or `Alt`+`B`; the three TAPE MEMORY buttons open it too (SAVE then exports the bank, LOAD opens the file picker, VERIFY just opens it). Close with Close, `Esc` or a click outside.

- **Patch list:** the 64 memories with names. Rows playing in a half are marked U, L or UL. Double-click a *number* to load that memory; double-click a *name* to rename it (Enter or clicking away keeps it, Esc reverts).
- **Copy a memory:** drag a row by its number onto another row. It overwrites the target and its name without asking (memory protect permitting). What is playing does not change.
- **Try a memory without selecting it:** drag a row onto the box *EDIT BUFFER (UPPER)* (or LOWER); the half then plays it in Manual.
- **Preset list:** A to H with their key mode and both patches; double-click to recall.
- **Files:** *Load file…* opens a `.vsx8` patch (into the edit buffer of the half you are editing, in Manual) or a `.vsx8bank` (replaces all 64 memories, names and presets; needs memory protect off; what is playing is not changed). You can also drop a file anywhere on the window. *Export bank* writes `VSX-8 bank.vsx8bank`; *Export patch* writes the current half's sound, named after it. In the web page exports are downloads. The DATA CHECK LED lights for 2 s after a successful load or export.
- Notices under the lists say what happened: *Loaded …*, *Exported …*, *Not a VSX-8 file: …*, *Could not read …*, *Memory is protected.*

### TUNE

Like analog hardware, VSX-8's oscillators are modelled with small errors that differ from voice to voice (how much is the *Voice variation* setting). An automatic tuning routine measures and corrects most of them each time VSX-8 starts. Press TUNE to run it again: its LED lights for 1 s and notes keep sounding while the pitches settle. Small differences of up to about 2 cents remain on purpose. MASTER TUNE shifts everything by up to ±50 cents.

### The display and its messages

Four red digits: the LOWER pair and the UPPER pair. Hover the display for the full names, for example *UPPER 23 BRASS · LOWER 15 BASS*.

| Shows | Meaning |
| --- | --- |
| `15 27` | The memory each half plays: Lower 15, Upper 27. |
| `   11` | WHOLE: the LOWER pair is blank. |
| `2.7.` | EDITED: that half's sound differs from its memory. |
| `--` | Manual (see [MANUAL](#manual)). |
| `3-` | First digit pressed, waiting 5 s for the second. |
| `SP` | Split learn: play the new split note. |
| `Pr` | Memory protected: the write, rename or load was blocked. |
| `ok` | Write completed. |
| `Er` | File error: not a valid VSX-8 file (or over 1 MiB). |
| `rE` | State reset: the saved state could not be read, so VSX-8 started fresh. |

The last four are messages: they show on the UPPER pair for 2 s, with their meaning in a tooltip under the display, and any touch on the panel dismisses them.

---

## Recipes: five sounds from a blank patch

**Start each one from INIT.** Select memory 11 (**1** then **1**, or `Alt`+`1` twice), or any of 21 to 88 on a fresh bank. Do not use MANUAL for this; it keeps the current sound. Set **KEY MODE** WHOLE.

INIT is VCO-1 alone, a saw at 8′, with the filter wide open, no modulation and instant on/off envelopes: a bright, buzzy organ tone. Every value below is the panel number; double-click a control to type it. Anything not mentioned stays as INIT has it. To keep a result: memory protect off, **WRITE**, then two digits.

### 1. Fat bass

1. **VCO-1** RANGE 16′, WAVEFORM saw.
2. **VCO-2** RANGE −12 (16′), FINE TUNE +7, WAVEFORM saw.
3. **SOURCE MIX** 5.0: both oscillators equally. The 7 cents between them make a slow, thick beating.
4. **VCF** CUTOFF FREQ 2.5, RES 2.6, SLOPE −24, ENV MOD 5.2 (switch on ENV-1), KEY FOLLOW 4.2.
5. **ENV-1** A 0, D 2.7, S 0, R 1.6: a quick filter snap at the start of each note.
6. **ENV-2** A 0, D 3.9, S 7.0, R 1.6.
7. **ASSIGN MODE** UNISON for all eight voices on one note, or SOLO for a single, tighter voice.
8. Optional: portamento switch ON, **PORTAMENTO** 4.0 for short slides.

**You hear:** a deep, round note with a short "dow" at the start. More snap: raise VCF ENV MOD. Darker: lower CUTOFF FREQ.

### 2. Soft pad

1. **VCO-1** WAVEFORM pulse.
2. **VCO MODULATOR** PWM switch LFO, PULSE WIDTH MOD 6.5.
3. **LFO** RATE 4.0 (about 0.5 Hz), WAVE FORM sine: the pulse width now drifts slowly.
4. **VCO-2** WAVEFORM saw (8′), FINE TUNE +8. **SOURCE MIX** 5.0.
5. **VCF** CUTOFF FREQ 4.5, RES 1.6, ENV MOD 3.4 (ENV-1), KEY FOLLOW 5.0.
6. **ENV-1** A 5.9, D 6.0, S 5.0, R 6.0: the filter opens slowly and settles.
7. **ENV-2** A 5.2, D 5.2, S 9.0, R 6.8: a slow swell and a release of about 1.5 s.
8. **ASSIGN MODE** POLY 1, so release tails overlap when you change chords.

**You hear:** a warm, slowly moving chord. The LFO is shared by everything in a half, so if you add vibrato (VCO MODULATOR LFO MOD) it will be at the same slow rate; use the pad for vibrato instead. In SPLIT under a bass, try **HPF** 1.5.

### 3. Sync lead

1. **VCO-2** SYNC ON, WAVEFORM saw, RANGE +7. VCO-1 (saw, 8′) now sets the pitch, and VCO-2's range sets the tone.
2. **SOURCE MIX** 8.0: mostly VCO-2, the synced one.
3. **VCO MODULATOR** destination switch VCO-2, ENV MOD 4.4.
4. **ENV-1** A 0, D 3.9, S 2.0, R 2.0: each note starts with a tearing sweep that settles.
5. **VCF** CUTOFF FREQ 7.0, RES 2.0, ENV MOD 2.5 (ENV-1).
6. **ENV-2** R 2.3 (A, D and S stay as INIT has them: instant, full).
7. **ASSIGN MODE** SOLO. Portamento switch ON, **PORTAMENTO** 5.0.
8. Vibrato on demand: **LFO** RATE 7.5, **LFO MOD RISE TIME** 6.4, then hold key `3` or the pad. Raise **LFO MOD VCO** for deeper vibrato.

**You hear:** a biting, vocal lead with a "yow" on each note. Turn VCO-2 RANGE while playing to hear what sync does. The pad is better than VCO MODULATOR LFO MOD here: with the switch on VCO-2, that slider would only wobble the tone, not the pitch.

### 4. Plucky arpeggio

1. **VCO-1** WAVEFORM square.
2. **VCO-2** RANGE +12 (4′), WAVEFORM sine. **SOURCE MIX** 3.0: a little clean octave on top.
3. **VCF** CUTOFF FREQ 3.0, RES 4.3, ENV MOD 5.6 (ENV-1), KEY FOLLOW 5.8.
4. **ENV-1** A 0, D 2.3, S 0, R 2.3.
5. **ENV-2** A 0, D 3.3, S 0, R 2.7: every note dies away even while held, which is what makes it pluck.
6. **ARPEGGIO** RANGE 2, MODE UP (the assign mode switches to POLY 2). **ARPEGGIO RATE** 6.0, about 6 steps per second, INT.
7. Hold a chord, for example `A` `D` `G` (C, E, G). Press **HOLD** UPPER to let it run on its own; a new chord of as many notes replaces it.

**You hear:** a bright, bouncing pattern over two octaves. Try U&D and RANDOM, or **VCF LFO MOD** 2.5 with LFO RATE 3.5 for a slow filter sweep across the pattern. Click the lit UP button to stop.

### 5. VCO-2 LOW FREQ as a modulator (and why it ticks)

1. **VCO-2** NORMAL / LOW FREQ switch to LOW FREQ. Leave SYNC OFF. WAVEFORM sine.
2. **SOURCE MIX** fully to VCO-1 (0.0). **This is what stops the ticking**: VCO-2 keeps working but is no longer heard directly.
3. **CROSS MOD** just past the point where it starts to act: type 1.1 (about ±34 cents). Each wheel click from there deepens it by a growing step: one click ±45 cents, two ±58 cents, five ±100 cents (a semitone each way); by 2.5 each click adds about 18 cents. VCO-1 now has a smooth vibrato.
4. **VCO-2** RANGE sets the speed: about 1 Hz at −12, 2 Hz at 0, 4 Hz at +12, 8 Hz at +24, in semitone steps between. FINE TUNE trims it.
5. Change VCO-2's WAVEFORM for other shapes: pulse (a square, with PULSE WIDTH MOD at 0) gives a trill from the note upward, about 3.6 semitones wide at CROSS MOD 1.5 and an octave at 2.5; saw gives a repeating slide that rises from the note.

**Why use it:** it is a second LFO that touches only VCO-1's pitch, so the real LFO stays free for the filter or pulse width. Every voice has its own VCO-2, running freely, so the notes of a chord wobble out of step with each other, a lively, chorus-like effect.

```
VCO-2 saw in LOW FREQ, about 2 Hz: one jump per cycle

     /|      /|      /
    / |     / |     /
   /  |    /  |    /
  /   |   /   |   /
 /    |  /    |  /
      ^tick   ^tick

VCO-2 square: two jumps per cycle

 +----+    +----+    +----+
 |    |    |    |    |    |
-+    +----+    +----+    +--
 ^    ^    ^    ^    ^    ^   tick on every edge
```

Half a second of VCO-2 in LOW FREQ. Too slow to be a pitch, the wave itself is inaudible; only its sudden jumps get through, as clicks. With SOURCE MIX at 0 you hear none of it, only its effect on VCO-1 through CROSS MOD.

**So, is the ticking normal?** Yes. With SOURCE MIX turned up past about 0.8, you hear VCO-2 itself: a saw ticks once per cycle, a pulse or square twice; a sine has no jumps and just makes a faint, slow pulsing. Three related surprises:

- **NOISE ignores LOW FREQ.** It is the half's ordinary noise source at any setting, so you get hiss, and through CROSS MOD a rough, noisy pitch rather than a slow random wander. For slow random steps use the LFO's RANDOM wave.
- **SYNC ON defeats LOW FREQ.** VCO-1 restarts VCO-2 hundreds of times a second, so the slow wave never gets going; with CROSS MOD up you get a fixed pitch shift instead of a wobble.
- **VCO MODULATOR still reaches VCO-2** when its switch is on BOTH or VCO-2: LFO MOD or ENV MOD then speed VCO-2 up and down.

---

## Troubleshooting and questions

### I hear nothing

Work down this list:

1. **Web page:** is the start card still there? Click it. Does the page show a message instead of the panel (wrong address, or *No audio output available*)? Open `http://localhost:5173` from `npm run web`.
2. **Computer keyboard:** press `M` (keyboard play is off in the plugin, and M toggles it everywhere). Click the panel so VSX-8 has focus; make sure no text field is being edited and no Ctrl, Alt or Cmd key is held.
3. **Levels:** **VOLUME** up, **VCA LEVEL** above 0. In SPLIT or DUAL, **BALANCE** not turned fully away from the half you play.
4. **The patch:** ENV-2 with A, D and S all at 0 gives only a click. A very low VCF CUTOFF with no ENV MOD is nearly silent, more so with the HPF high. SOURCE MIX at VCO-2 with VCO-2 in LOW FREQ gives only ticks. Select memory 11 (INIT) to check that sound comes out at all.
5. **The arpeggio:** if an ARPEGGIO MODE LED is lit with INT/EXT on EXT and no MIDI clock arriving, nothing plays. Click the lit mode button to turn it off.
6. **MIDI:** omni is on by default; if you turned it off, the keyboard's channel must match the receive channel. In the web page, tick the input in Settings and use a browser with Web MIDI. In the standalone, check *Audio/MIDI devices…* for both the output and the MIDI input. Notes below MIDI 24 are ignored.
7. **Held keys after a mode change:** changing key mode, assign mode or arpeggio silences keys you are holding; lift and press them again.
8. **Full polyphony:** with 8 keys held in WHOLE (4 per half in SPLIT or DUAL) in a POLY mode or UNISON, a further key stays silent until you release another key, and sounds then only if you are still holding it.

### Rhythmic ticking when I switch VCO-2 to LOW FREQ

Normal. VCO-2 is now a slow wave of about 1 to 8 Hz, and what you hear of it is its jumps, one tick per cycle for a saw, two for a pulse or square. Turn **SOURCE MIX** fully to VCO-1 and use **CROSS MOD** to hear it as modulation. Details in the [LOW FREQ recipe](#5-vco-2-low-freq-as-a-modulator-and-why-it-ticks).

### Notes keep sounding after I let go

A HOLD LED is lit, the hold pedal is down (`Space`, CC64), or ENV-2's release is long. Switch HOLD off, or release the pedal, which also switches the HOLD buttons it controls off. From MIDI, "all notes off" (CC123) or "all sound off" (CC120) clears everything.

### I move a control and nothing happens

Usually another control is holding it at zero. The common cases:

| Control | Why it seems dead |
| --- | --- |
| A depth slider near the bottom | VCF LFO MOD, ENV MOD, PULSE WIDTH MOD, CROSS MOD, HPF, RES and KEY FOLLOW do very little below about 1.2 (VCO ENV MOD below 0.7; VCF LFO MOD moves the cutoff only about ±13 cents at 1.0), as on the original. VCO MODULATOR LFO MOD also passes a few cents only at about 1.2 (±4 cents) and grows slowly: ±9 cents at 1.5, ±21 cents at 2.0. Move it further up. |
| VCF ENV MOD | The VCF switch selects the other envelope; or CUTOFF FREQ is already at 10 (as in INIT), so the filter cannot open further. |
| ENV-1 sliders | ENV-1 never sets loudness. It acts only through VCO MODULATOR ENV MOD, PWM mode ENV-1, or the VCF when its switch is on ENV-1. |
| VCO MODULATOR ENV MOD | In INIT, ENV-1's sustain is 10, so this raises the pitch and keeps it up. Lower ENV-1 S to get a sweep. |
| PULSE WIDTH MOD | Only PULSE waveforms react. VCO-1 SQUARE is fixed. |
| Any VCO-2 control | SOURCE MIX is at VCO-1 and neither SYNC nor CROSS MOD is in use, so VCO-2 is not heard. |
| VCO-2 RANGE with SYNC ON | It changes the tone, not the pitch. That is what sync is. |
| LFO MOD sliders | DELAY TIME is up and you have not held a note long enough; or LFO RATE is at 0 (one cycle takes 30 s). |
| VCO MODULATOR LFO / ENV MOD | The destination switch points at an oscillator you cannot hear. |
| VCF RES | The cutoff is very low; resonance fades away down there. |
| BALANCE | No effect in WHOLE. |
| PANEL MODE LOWER | Disabled in WHOLE. DAW automation of "Lower …" parameters is silent in WHOLE too. |
| PORTAMENTO | Its switch is OFF (the default); or it is on UPPER ONLY and you are playing the Lower half. |
| BEND VCF, LFO MOD VCF | VCF BEND or VCF MOD is OFF (the default). |
| Pad | LFO MOD VCO and LFO MOD VCF are at 0, or both VCO MOD and VCF MOD are off. |
| ARPEGGIO RATE | The clock is on EXT. |
| Velocity, keys C / V | *Velocity → VCA* is off in Settings (the default). |
| Any patch control | PANEL MODE is on the half you are not playing (SPLIT or DUAL). |

### Resonance never whistles or oscillates on its own

By design. VCF RES at 10 rings strongly but stays below self-oscillation, as the circuit VSX-8 models does. With no input the filter is silent.

### Every note sounds slightly different, or the voices are a little out of tune

That is *Voice variation* (50 % by default): small differences in tuning, pulse width, level, cutoff, resonance, envelope times and LFO speed between voices, as in analog hardware. Press TUNE to retune. Set Voice variation to 0 % in Settings for identical voices; changing it stops sounding notes and retunes.

### The sound distorts with big chords or UNISON

Eight voices at full level can reach the output's limit. Turn **VOLUME** down a little.

### WRITE shows Pr

Memory protect is on (the default). Turn it off in the bank manager or Settings and write again.

### Er when loading a file

The file is not a valid VSX-8 patch or bank, or it is larger than 1 MiB. The bank manager's notice names the file.

### rE at start, or a message that changes cannot be saved

`rE` means the saved state could not be read and VSX-8 started with defaults; the standalone keeps the unreadable file as `state.bad` beside `state.bin`. *Could not save state: …* in Settings (standalone) or the banner *Changes will not be saved in this browser* (web) means VSX-8 keeps running, but your changes are not stored.

### Where is everything saved, and how do I start over?

VSX-8 saves automatically; there is no save button for the state.

- **Standalone:** `state.bin` in `~/Library/Application Support/VSX-8/` (Windows `%APPDATA%\VSX-8\`, Linux `~/.config/VSX-8/`).
- **Web page:** the browser's storage for the page (an IndexedDB database named `vsx8`). Two tabs save separately; the last one wins.
- **Plugin:** inside each DAW project.

To get the factory sounds back but keep your settings, load [`banks/vsx8-default.vsx8bank`](../banks/vsx8-default.vsx8bank) in the bank manager (memory protect off). To start completely fresh: in the standalone, quit and move `state.bin` out of that folder; in the web page, clear the site data for `localhost:5173` in the browser and reload; in a DAW, insert a new instance. VSX-8 has no reset button.

---

## Reference

### Shortcuts

| Keys | Action |
| --- | --- |
| `Alt`+`B` | Bank manager |
| `Alt`+`,` | Settings |
| `Alt`+`M` | MANUAL |
| `Alt`+`W` | WRITE |
| `Alt`+`1` … `8` | PATCH NUMBER 1 to 8 |
| `Esc` | Close the bank manager or Settings |
| `Shift`+click SPLIT | Start or stop split learn (`Shift`+`Enter` when focused). Shift+click anywhere else is a plain click. |
| `Tab` | Move focus through every control, row by row. Never captured by the note keys. |

Alt is Option on a Mac. Shortcuts never play notes. The note keys are in [Playing with the computer keyboard](#playing-with-the-computer-keyboard).

### Mouse and focused controls

| Control | Mouse | Keyboard (when focused) |
| --- | --- | --- |
| Sliders, knobs | Drag up or down (1 step per pixel; hold Ctrl or Cmd for fine steps). Wheel ±1, Shift+wheel ±10. Double-click to type a value 0.0 to 10.0; Enter keeps it, Esc reverts. | Up/Right +1, Down/Left −1, with Shift ±10; Home, End for minimum, maximum. |
| VCO-2 RANGE | Moves in semitones (drag 5 px per step). Type semitones, −12 to +24. | As sliders. |
| FINE TUNE, MASTER TUNE | Type cents, −50.0 to +50.0. | As sliders. |
| Switches, selectors | Click a position, or wheel one position. | Up, Down. |
| Buttons | Click. | Enter (Space too, when keyboard play is off). |
| Bender | Press anywhere on it and drag sideways; full at 60 px; springs back on release. | Left, Right while held. |
| Pad | Held while the mouse button is down. | Held while Enter is down. |

Hovering shows the tooltip and never changes a value.

### MIDI control changes

Control changes act on the half shown by PANEL MODE. Sliders take the full 0–127 range; switches split it into equal parts (for a 4-position switch: 0–31, 32–63, 64–95, 96–127).

| CC | Controls |
| --- | --- |
| 1 | LFO pad: held at 64 and above |
| 5, 65 | Portamento time; portamento ON (64+) or OFF |
| 7, 8 | Master volume, balance |
| 64 | Hold pedal: down at 64 and above |
| 3, 9, 12 | LFO rate, delay time, waveform |
| 13, 14, 15 | VCO MODULATOR LFO MOD, ENV MOD, VCO-1/BOTH/VCO-2 |
| 16, 17 | Pulse width mod, PWM mode |
| 18, 19, 20 | Cross mod, VCO-1 range, VCO-1 waveform |
| 21–25 | Sync, VCO-2 NORMAL/LOW FREQ, VCO-2 range, fine tune, waveform |
| 26, 27 | Source mix, HPF cutoff |
| 74, 71, 28, 29, 30, 31, 70 | VCF cutoff, resonance, slope, ENV MOD, ENV-1/ENV-2, LFO MOD, key follow |
| 78, 79 | VCA level, VCA LFO MOD |
| 102–107 | ENV-1 A, D, S, R, key follow, polarity |
| 73, 75, 76, 72, 77 | ENV-2 A, D, S, R, key follow |
| 120 | All sound off: silence at once |
| 123 | All notes off: release everything, clear held notes and the arpeggio's notes (HOLD and arpeggio settings stay) |

**Program change:** 0–63 select memories 11 to 88 for the panel half; 64–71 recall presets A–H; 72–127 are ignored. **Pitch bend** moves the bender. **MIDI clock** (and Start) drives the arpeggio in EXT. Changing the receive channel or omni, or unplugging a MIDI input, acts as "all notes off".

### Settings

Open with **SETTINGS** or `Alt`+`,`. Changes apply at once and are saved.

| Setting | Values (default) | What it does |
| --- | --- | --- |
| Split point | 37–96 (C4, 60) | Lowest note of the Upper half in SPLIT. |
| MIDI receive channel, omni | 1–16 (1), on/off (on) | Which MIDI channel plays; omni accepts all. |
| Memory protect | on/off (on) | Blocks writes, renames, drags onto memories and bank loads. |
| Key CV resolution | 14-bit / 12-bit (14-bit) | 12-bit imitates early hardware: slightly coarser tuning steps (up to about 1.5 cents). |
| Voice variation | 0–100 % in 10s (50 %) | How much the eight voices differ. Changing it stops notes and retunes. |
| Output routing | MIX / SPLIT (MIX) | SPLIT: Lower on the left channel, Upper on the right. |
| Velocity → VCA | off/on (off) | Play harder for louder notes. |
| External clock division | 8th, 8th triplet, 16th (16th) | Arpeggio step length in EXT. |
| Oversampling | 2× / 4× (2×) | 4× is cleaner on very high and heavily modulated sounds and costs more processing. Changing it stops notes. |
| Computer keyboard play | on/off (on; off in the plugin) | Same as `M`. |
| Zoom | Fit, 50–200 % (Fit) | Panel size. Desktop: sets the window size. Web: the largest scale the page may use. |
| Devices | standalone: *Audio/MIDI devices…*; web: MIDI input checkboxes | Output, sample rate, buffer size, MIDI inputs. Without MIDI the web page says *MIDI not available — use the computer keyboard.* |

### Files

| File | Holds |
| --- | --- |
| `.vsx8` | One patch and its name (JSON). Loads into the edit buffer of the panel half. |
| `.vsx8bank` | All 64 memories with names and the 8 presets (JSON). Loading replaces the whole bank. |
| `state.bin` | Standalone: everything (bank, both sounds, settings). Written automatically. |
| `bank.vsx8bank` | Standalone: a copy of the bank written beside `state.bin`, for you to keep or share. |

*Written for VSX-8 0.2.4, from its [specification](../SPEC.md) (v1.10). Slider-to-value figures are calculated from the specified engine laws; the recipe settings are suggestions to start from.*
