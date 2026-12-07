#!/usr/bin/env python3
"""The hardware measurement protocol of SPEC §15.4, rendered as MIDI files and a results template.

A hardware owner tunes the unit (TUNE), sets the panel by hand as each step says, plays the step's
MIDI file into the unit and records the Upper output at 96 kHz / 24 bit, one WAV file per step, named
like the MIDI file (01-res-24-0.wav for 01-res-24-0.mid). tools/capture/analyze.py then measures the
recordings and the model's renders of the same steps with the same analysis code (vjp8_capture,
which uses the engine tests' tests/support/dsp.cpp) and fills in the results table.

Writes into the output directory (default build/capture):
  midi/NN-<step>.mid   one MIDI file per step (channel 1)
  protocol.mid         all steps in one file, 20 s apart, each preceded by a marker naming the step
  steps/NN-<step>.txt  the step for the model render (vjp8_capture render)
  protocol.json        the steps: panel settings, notes, measurement
  results.csv          the results template: one row per measured quantity; model and hardware
                       columns empty (analyze.py fills them); the §15.4 items that are not audio
                       measurements (TP2, TP7, scope and observation items) are listed as manual rows

Usage: tools/capture/protocol.py [--out DIR]
"""
import argparse
import csv
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from make_default_bank import BYTE_KEYS, SWITCH_KEYS, INIT_BYTES, INIT_SWITCHES  # noqa: E402

# Panel labels for the hand-set instructions.
LABELS = {
    "lfo_rate": "LFO RATE", "lfo_delay": "LFO DELAY TIME", "vco_lfo": "VCO LFO MOD", "vco_env": "VCO ENV MOD",
    "pwm": "PWM", "xmod": "CROSS MOD", "vco2_range": "VCO-2 RANGE", "vco2_fine": "VCO-2 FINE TUNE",
    "mix": "SOURCE MIX", "hpf": "HPF", "vcf_freq": "VCF CUTOFF", "vcf_res": "VCF RES", "vcf_env": "VCF ENV MOD",
    "vcf_lfo": "VCF LFO MOD", "vcf_kf": "VCF KEY FOLLOW", "vca_level": "VCA LEVEL",
    "env1_a": "ENV-1 A", "env1_d": "ENV-1 D", "env1_s": "ENV-1 S", "env1_r": "ENV-1 R",
    "env2_a": "ENV-2 A", "env2_d": "ENV-2 D", "env2_s": "ENV-2 S", "env2_r": "ENV-2 R",
}
SWITCH_TEXT = {
    "lfo_wave": ["SINE", "SAW", "SQUARE", "RANDOM"], "mod_dest": ["VCO-1", "BOTH", "VCO-2"],
    "pwm_mode": ["LFO", "MANUAL", "ENV-1"], "vco1_range": ["16'", "8'", "4'", "2'"],
    "vco1_wave": ["TRIANGLE", "SAW", "PULSE", "SQUARE"], "sync": ["OFF", "ON"], "vco2_mode": ["NORMAL", "LOW FREQ"],
    "vco2_wave": ["SINE", "SAW", "PULSE", "NOISE"], "vcf_slope": ["-12 dB", "-24 dB"],
    "vcf_env_sel": ["ENV-1", "ENV-2"], "vca_lfo": ["0", "1", "2", "3"], "env1_kf": ["OFF", "ON"],
    "env1_pol": ["NORMAL", "INVERTED"], "env2_kf": ["OFF", "ON"],
}
ASSIGN = ["SOLO", "UNISON", "POLY 1", "POLY 2"]
POSITIONS = [0.0, 2.5, 5.0, 7.5, 10.0]


def byte(pos):
    """Slider position 0-10 to the byte the hardware reads (the byte is slider travel, R-E16)."""
    return int(pos * 25.5 + 0.5)


def step(sid, item, constants, panel, quantities, measure, window=None, notes=((1.5, 7.5, 60),), seconds=9.0,
         assign=2):
    fields = dict(INIT_BYTES)
    fields.update(INIT_SWITCHES)
    fields.update(panel)
    return {"id": sid, "item": item, "constants": constants, "panel": panel, "fields": fields, "assign": assign,
            "notes": [list(n) for n in notes], "seconds": seconds, "measure": measure,
            "window": list(window) if window else None, "quantities": quantities}


NOISE = {"mix": 255, "vco2_wave": 3}
TONE = {"vco1_wave": 3}  # VCO-1 square, SOURCE MIX at VCO-1


def steps():
    s = []
    for slope, name in ((1, "24"), (0, "12")):
        for pos in POSITIONS:
            s.append(step(f"res-{name}-{pos:g}", "Resonance maximum and law; compensation", "k = 3.8 g(u); 0.23",
                          {**NOISE, "vcf_freq": byte(5), "vcf_res": byte(pos), "vcf_slope": slope},
                          [("peak_hz", "Hz"), ("peak_db_re_100hz", "dB")], "spectrum", (1.0, 4.5)))
    for kf in (0.0, 10.0):
        for pos in (0.0, 2.0, 4.0, 6.0, 8.0, 10.0):
            s.append(step(f"cutoff-{pos:g}-kf{kf:g}", "Cutoff end points and key follow", "36.80 Hz, 8.966 octaves; key follow 1:1 at 7.5, 140 % at 10",
                          {**NOISE, "vcf_freq": byte(pos), "vcf_res": byte(7.5), "vcf_kf": byte(kf)},
                          [("peak_hz", "Hz")], "spectrum", (1.0, 4.5)))
    for pos in POSITIONS:
        s.append(step(f"hpf-{pos:g}", "HPF range and law", "8 Hz ... 4 kHz, linear in g(u)", {**NOISE, "hpf": byte(pos)},
                      [("corner_hz", "Hz")], "spectrum", (1.0, 4.5)))
    for pos in POSITIONS:
        s.append(step(f"env-attack-{pos:g}", "Envelope law, attack shape", "1 ms ... 6 s through the pull-up pot; target 1.5",
                      {**TONE, "env2_a": byte(pos), "env2_d": 0, "env2_s": 255, "env2_r": 0},
                      [("rise_10_90_s", "s")], "envelope", None, ((1.5, 13.5, 60),), 15.0))
    for pos in POSITIONS:
        s.append(step(f"env-decay-{pos:g}", "Envelope law (decay)", "1 ms ... 12 s through the pull-up pot",
                      {**TONE, "env2_a": 0, "env2_d": byte(pos), "env2_s": 0, "env2_r": 0},
                      [("fall_90_10_s", "s")], "envelope", None, ((1.5, 13.5, 60),), 15.0))
    for pos in POSITIONS:
        s.append(step(f"env-release-{pos:g}", "Envelope law (release)", "1 ms ... 12 s through the pull-up pot",
                      {**TONE, "env2_a": 0, "env2_d": 0, "env2_s": 255, "env2_r": byte(pos)},
                      [("fall_90_10_s", "s")], "envelope", None, ((1.5, 4.5, 60),), 18.0))
    for note in (36, 96):
        s.append(step(f"env-kf-{note}", "Envelope key follow", "times halved at the top key",
                      {**TONE, "env2_a": 0, "env2_d": byte(7.5), "env2_s": 0, "env2_r": 0, "env2_kf": 1},
                      [("fall_90_10_s", "s")], "envelope", None, ((1.5, 13.5, note),), 15.0))
    for pos in POSITIONS:
        long = pos == 0.0  # 0.034 Hz: 30 s per period
        s.append(step(f"lfo-rate-{pos:g}", "LFO rate law", "0.0337 ... 30 Hz, 9.8 octaves",
                      {**TONE, "lfo_rate": byte(pos), "lfo_wave": 2, "vca_lfo": 3},
                      [("hz", "Hz")], "modrate", (0.5, 62.0 if long else 12.0),
                      ((1.5, 64.5 if long else 14.5, 60),), 65.0 if long else 15.0))
    for rng in (0, 3):
        for note in (36, 48, 60, 72, 84, 96):
            s.append(step(f"pitch-{SWITCH_TEXT['vco1_range'][rng].strip(chr(39))}-{note}", "VCO errors after tuning",
                          "S +/- 0.1 %, O +/- 10 cents, tau_h +/- 0.3 us, P +/- 2 cents",
                          {**TONE, "vco1_range": rng}, [("hz", "Hz")], "pitch", (1.0, 3.0),
                          ((1.5, 5.5, note),), 7.0, assign=0))
    s.append(step("noise-level", "Noise level and spectrum", "RMS 0.167, white", NOISE, [("dbfs", "dBFS")], "level",
                  (1.0, 4.5)))
    s.append(step("level-1-voice", "Output level reference", "-24 dBFS per voice", {}, [("dbfs", "dBFS")], "level",
                  (1.0, 4.5)))
    s.append(step("level-unison", "Output level reference", "-24 dBFS per voice", {}, [("dbfs", "dBFS")], "level",
                  (1.0, 4.5), assign=1))
    # Steps for the open questions of the service-notes review, appended so earlier steps keep their numbers.
    square_lfo = {"lfo_wave": 2, "lfo_delay": 0}
    for pos in (1.0, 1.5, 2.0, 3.0, 5.0, 7.0, 10.0):
        s.append(step(f"vco-lfo-{pos:g}", "VCO LFO MOD curve",
                      "g^1.5 of the soft-knee control stage (D); +/-1 octave at 10",
                      {**TONE, **square_lfo, "lfo_rate": byte(5), "vco_lfo": byte(pos)},
                      [("lo_hz", "Hz"), ("hi_hz", "Hz"), ("swing_cents", "cents")], "moddepth", (1.0, 6.0),
                      ((1.5, 9.5, 60),), 11.0))
    for pos in (0.0, 5.0, 10.0):
        s.append(step(f"lfo-delay-{pos:g}", "LFO delay: span, onset threshold, fade shape",
                      "Td 0.68 ms ... 4 s (differential pair, 12.5 octaves); soft onset, knee at 0.12 Td",
                      {**TONE, **square_lfo, "lfo_rate": byte(7), "vco_lfo": byte(5), "lfo_delay": byte(pos)},
                      [("vib_onset_s", "s"), ("vib_full_s", "s"), ("t10_s", "s"), ("t50_s", "s"),
                       ("t90_s", "s")], "moddelay",
                      (0.0, 8.0), ((1.5, 9.5, 60),), 10.0))
    for pos in (1, 2, 3):
        # VCO LFO MOD 3.0 (+/-53 cents) marks the LFO's sign: loud_cents > 0 means the level dips on the negative
        # half. The centre pitch comes from the quiet half; at position 3 (silent) from the nominal 261.626 Hz.
        s.append(step(f"tremolo-{pos}", "VCA LFO MOD depths and polarity",
                      "full wave with offset; relative 0.234, 0.532, 1; deeper on the LFO's negative half (loud half at +53 cents)",
                      {**TONE, **square_lfo, "lfo_rate": byte(5), "vca_lfo": pos, "vco_lfo": byte(3.0)},
                      [("hi_dbfs", "dBFS"), ("lo_dbfs", "dBFS"), ("depth_db", "dB"), ("loud_cents", "cents")],
                      "modlevel", (1.0, 6.0, 261.626), ((1.5, 9.5, 60),), 11.0))
    # Follow-ups after the second pass, appended so earlier steps keep their numbers.
    for pos in (0.5, 1.0, 1.5, 2.0, 3.0, 5.0, 7.0, 10.0):
        # ENV-1 held at full (sustain 10): the pitch at the envelope peak, in cents against the nominal C4
        # (261.626 Hz). The protocol has no 8' step at VCO ENV MOD 0; the nearest is pitch-16-60, an octave lower.
        s.append(step(f"vco-env-{pos:g}", "Control-stage knee (VCO ENV MOD sweep)",
                      "3 octaves x g(u) of the soft-knee control stage, beta = 0.1276; B3 has 560 Ohm under the pot",
                      {**TONE, "vco_env": byte(pos), "env1_a": 0, "env1_d": 0, "env1_s": 255, "env1_r": 0},
                      [("hz", "Hz"), ("cents", "cents")], "pitch", (1.0, 3.0, 261.626),
                      ((1.5, 5.5, 60),), 7.0, assign=0))
    for pos in (1, 2, 3):
        # LFO DELAY TIME 9.2 is a 2.06 s delay: right after gate-on only the offset acts, after the delay the
        # whole tremolo (AC-E9.4, D-075).
        s.append(step(f"tremolo-delay-{pos}", "VCA LFO MOD switched on before the LFO delay lets the LFO in",
                      "offset not delayed: 1 - 0.588 d at once (0.86, 0.69, 0.41); after the delay between 1 - d and "
                      "1 - 0.176 d; d = 0.234, 0.532, 1",
                      {**TONE, **square_lfo, "lfo_rate": byte(5), "vca_lfo": pos, "lfo_delay": byte(9.2)},
                      [("offset_dbfs", "dBFS"), ("hi_dbfs", "dBFS"), ("lo_dbfs", "dBFS"), ("offset_db_re_hi", "dB"),
                       ("depth_db", "dB")], "delaylevel", (0.0, 7.5, 0.15, 3.0), ((1.5, 9.5, 60),), 11.0))
    for i, st in enumerate(s):
        st["file"] = f"{i + 1:02d}-{st['id']}"
    return s


# §15.4 rows that are not measured from these recordings.
MANUAL = [
    ("No firmware table between pot and DAC", "R-E16", "Voltage at TP2 while VCF CUTOFF is moved through 0, 2.5, 5, 7.5, 10"),
    ("VCA envelope threshold", "0.06", "Level of a slow release against ENV-2 at TP7"),
    ("VCA LEVEL input network", "knee near byte 2; about 1 % (-40 dB) at LEVEL 0", "Level of a held square at VCA LEVEL 0, 0.5, 1, 2.5, 5 against 10"),
    ("LFO delay at slider 0", "0.68 ms; soft onset, knee at 0.08 ms", "Scope the vibrato onset at delay 0 (the lfo-delay steps resolve about 20 ms)"),
    ("VCF LFO, bender and pad depths", "3 octaves each", "Peak frequency at the LFO extremes, lever at both ends"),
    ("LOW FREQ range", "2.04 Hz at 8'", "VCO-2 pulse at PWM 0 in LOW through cross mod; period at 16', 8', 4', 2'"),
    ("Cross-mod law", "from 0 V for saw and pulse (SCH); g(u) anchored at +3 octaves at slider 5", "VCO-1 pitch with VCO-2 in LOW at cross mod 2.5, 5, 7.5, 10, both pitches against VCO-1's own"),
    ("PWM in LFO and ENV-1 modes", "square <-> limit; signed envelope", "Scope the pulse at PWM 10 in each mode"),
    ("Waveform polarities; sine and triangle purity", "R-E5", "Scope VCO-1 and VCO-2 with sync on"),
    ("Bender range, pad rise time, portamento range", "1500 cents; audio taper, tau 7 ms ... 1.1 s; 2 ms...1.5 s", "Lever, rise 10, glides"),
    ("VCO errors 15 minutes after TUNE", "R-E14", "Repeat the pitch steps 15 minutes later"),
    ("Other voice deviations and LFO matching", "R-E14", "Per-voice level, cutoff and envelope times"),
    ("Assignment details", "§7.2", "Scripted note patterns in test mode and normal mode"),
    ("Arpeggio details", "R-A4", "Scripted patterns at rate 0"),
    ("Power-on TUNE mute, patch storage of assign mode", "not reproduced / not stored", "Observation"),
]


def panel_text(st):
    parts = []
    for k, v in st["panel"].items():
        if k in LABELS:
            parts.append(f"{LABELS[k]} {v / 25.5:.1f}")
        else:
            parts.append(f"{k.upper().replace('_', ' ')} {SWITCH_TEXT[k][v]}")
    parts.append(f"ASSIGN {ASSIGN[st['assign']]}")
    return "INIT patch (R-P6), then " + ", ".join(parts)


def midi_file(tracks_events):
    """A type-0 SMF; events are (seconds, bytes). 480 ticks per quarter at 120 bpm: 960 ticks/s."""
    def vlq(n):
        out = [n & 0x7F]
        n >>= 7
        while n:
            out.insert(0, 0x80 | (n & 0x7F))
            n >>= 7
        return bytes(out)
    data = b"\x00\xff\x51\x03\x07\xa1\x20"  # tempo 500000 us per quarter
    now = 0
    for t, ev in sorted(tracks_events, key=lambda e: (e[0], e[1][0] & 0xF0 != 0x80)):
        tick = int(round(t * 960))
        data += vlq(tick - now) + ev
        now = tick
    data += b"\x00\xff\x2f\x00"
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(data)) + data


def note_events(st, offset=0.0):
    ev = []
    for on, off, note in st["notes"]:
        ev.append((offset + on, bytes([0x90, note, 100])))
        ev.append((offset + off, bytes([0x80, note, 0])))
    return ev


def step_file(st):
    lines = [f"# {st['id']}: {st['item']}", f"seconds {st['seconds']}"]
    for i, k in enumerate(BYTE_KEYS + SWITCH_KEYS):
        lines.append(f"field {i} {st['fields'].get(k, 0)}")
    lines.append(f"perf Assign {st['assign']}")
    for on, off, note in st["notes"]:
        lines.append(f"note {on} {off} {note} 100")
    return "\n".join(lines) + "\n"


def template_rows(all_steps):
    rows = []
    for st in all_steps:
        for q, unit in st["quantities"]:
            rows.append({"step": st["file"], "item": st["item"], "constants": st["constants"], "panel": panel_text(st),
                         "quantity": q, "unit": unit, "model": "", "hardware": "", "difference": ""})
    for item, constants, how in MANUAL:
        rows.append({"step": "manual", "item": item, "constants": constants, "panel": how, "quantity": "", "unit": "",
                     "model": "", "hardware": "", "difference": ""})
    return rows


FIELDS = ["step", "item", "constants", "panel", "quantity", "unit", "model", "hardware", "difference"]


def write_csv(path, rows):
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=FIELDS)
        w.writeheader()
        w.writerows(rows)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=str(ROOT / "build" / "capture"))
    out = Path(ap.parse_args().out)
    (out / "midi").mkdir(parents=True, exist_ok=True)
    (out / "steps").mkdir(parents=True, exist_ok=True)
    all_steps = steps()
    combined, t = [], 0.0
    for st in all_steps:
        (out / "midi" / f"{st['file']}.mid").write_bytes(midi_file(note_events(st)))
        (out / "steps" / f"{st['file']}.txt").write_text(step_file(st))
        name = st["file"].encode()
        combined.append((t, b"\xff\x06" + bytes([len(name)]) + name))
        combined += note_events(st, t)
        t += st["seconds"] + 20.0
    (out / "protocol.mid").write_bytes(midi_file(combined))
    (out / "protocol.json").write_text(json.dumps(
        [{**st, "panel_text": panel_text(st)} for st in all_steps], indent=2) + "\n")
    write_csv(out / "results.csv", template_rows(all_steps))
    print(f"{len(all_steps)} steps written to {out}")


if __name__ == "__main__":
    main()
