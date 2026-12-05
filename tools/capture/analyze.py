#!/usr/bin/env python3
"""Compares hardware recordings with the model (SPEC §15.4, §14 tools/capture).

For every step of tools/capture/protocol.py, renders the model (vjp8_capture render) and measures the
render and, where it exists, the hardware recording <recordings>/<NN-step>.wav with the same analysis
code (vjp8_capture measure, built on the engine tests' tests/support/dsp.cpp). Writes the results
table with the model value, the hardware value and their difference (cents for frequencies, the plain
difference otherwise). Levels in dBFS depend on the recording gain: compare the level steps with
each other (one voice against unison, noise against a voice), not with the model's absolute values.

Usage: tools/capture/analyze.py [--protocol DIR] [--recordings DIR] [--capture BIN] [--only TEXT]
  --protocol    the directory written by protocol.py (default build/capture; written if missing)
  --recordings  the hardware WAV files (default <protocol>/recordings); missing files are left blank
  --capture     the vjp8_capture executable (default build/tools/capture/vjp8_capture)
  --only        only the steps whose name contains TEXT
"""
import argparse
import math
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import protocol  # noqa: E402


def measure(capture, st, wav):
    args = [str(capture), "measure", st["measure"], str(wav)]
    if st["window"]:
        args += [str(v) for v in st["window"]]
    out = subprocess.run(args, check=True, capture_output=True, text=True).stdout
    return {k: float(v) for k, v in (line.split("=", 1) for line in out.split())}


def difference(q, unit, model, hw):
    if unit == "Hz" and model > 0 and hw > 0:
        return f"{1200.0 * math.log2(hw / model):+.1f} cents"
    return f"{hw - model:+.4g} {unit}"


def main():
    root = protocol.ROOT
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--protocol", default=str(root / "build" / "capture"))
    ap.add_argument("--recordings")
    ap.add_argument("--capture", default=str(root / "build" / "tools" / "capture" / "vjp8_capture"))
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    pdir = Path(a.protocol)
    if not (pdir / "steps").is_dir():
        subprocess.run([sys.executable, str(Path(__file__).with_name("protocol.py")), "--out", str(pdir)], check=True)
    rec = Path(a.recordings) if a.recordings else pdir / "recordings"
    capture = Path(a.capture)
    if not capture.exists():
        sys.exit(f"{capture} not found: build it with cmake --build build --target vjp8_capture")
    (pdir / "model").mkdir(exist_ok=True)
    all_steps = protocol.steps()
    rows = protocol.template_rows(all_steps)
    by_step = {}
    for r in rows:
        by_step.setdefault(r["step"], []).append(r)
    for st in all_steps:
        if a.only not in st["file"]:
            continue
        model_wav = pdir / "model" / f"{st['file']}.wav"
        subprocess.run([str(capture), "render", str(pdir / "steps" / f"{st['file']}.txt"), str(model_wav)], check=True)
        model = measure(capture, st, model_wav)
        hw_wav = rec / f"{st['file']}.wav"
        hw = measure(capture, st, hw_wav) if hw_wav.exists() else None
        for r in by_step[st["file"]]:
            q = r["quantity"]
            r["model"] = f"{model[q]:.6g}"
            if hw:
                r["hardware"] = f"{hw[q]:.6g}"
                r["difference"] = difference(q, r["unit"], model[q], hw[q])
            print(f"{st['file']:28s} {q:18s} model {r['model']:>12s}  hardware {r['hardware'] or '-':>12s}  "
                  f"{r['difference']}")
    protocol.write_csv(pdir / "results.csv", rows)
    print(f"results: {pdir / 'results.csv'}")


if __name__ == "__main__":
    main()
