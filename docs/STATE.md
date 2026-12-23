# State blob, version 3

The state blob (SPEC §4.7) holds everything VSX-8 saves: in a plugin instance it is what the host stores in the project; the standalone writes it to `state.bin`; the web page keeps it in IndexedDB under `vsx8/state/current`. It is written by `serializeState` and read by `deserializeState` in `core/files/state.cpp`.

All integers are little-endian. Sizes are in bytes. A "slot body" is 51 bytes: the 24 patch bytes B0–B23, the 14 switch fields W0–W13 (stored as written, read through §4.1), and the patch name as 13 bytes (up to 12 ASCII characters 0x20–0x7E, no trailing spaces, NUL-padded).

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | Magic `VSX8` (blobs written before the rename carry `VJP8`, which is also read) |
| 4 | 2 | Version, `3` |
| 6 | 64 × 51 | Bank: slots 1–64, each a slot body |
| 3270 | 8 × 3 | Patch presets A–H: key mode (0 DUAL, 1 SPLIT, 2 WHOLE), Lower slot (1–64), Upper slot (1–64) |
| 3294 | 53 | Upper edit buffer: slot body, current slot (0–63), flags (bit 0 EDITED, bit 1 Manual) |
| 3347 | 53 | Lower edit buffer: the same |
| 3400 | 28 | Performance settings, one byte each, in the order of §4.3: key mode, split point, panel mode, assign mode, hold Lower, hold Upper, arpeggio mode, arpeggio range (1–4), arpeggio rate, arpeggio clock, portamento time, portamento mode, bend VCO sensitivity, bend VCF sensitivity, bend VCO-1 switch, bend VCO-2 switch, bend VCF switch, LFO mod VCO sensitivity, LFO mod VCF sensitivity, LFO mod VCO switch, LFO mod VCF switch, LFO mod rise time, balance, master tune, master volume, MIDI receive channel (1–16), omni, memory protect |
| 3428 | 1 | Last recalled or written patch preset (0–7), 255 for none |
| 3429 | 8 | Settings (§4.5): key-CV resolution (14 or 12), voice variation (0–100), output routing (0 MIX, 1 SPLIT), Velocity → VCA (0/1), external clock division (12, 8 or 6), oversampling (2 or 4), computer keyboard play (0/1), zoom (0 = Fit, else 50–200) |
| 3437 | 25 | Controller map (SPEC R-M3): name, up to 24 ASCII characters 0x20–0x7E, no trailing spaces, NUL-padded |
| 3462 | 128 | Controller map: the control number of each CC 0–127, 0 for unassigned. The numbers are listed in SPEC R-M3 |
| 3590 | 128 | Controller map: the mode of each CC 0–127 (0 Value, 1 Step, 2 On/Off), 0 for an unassigned CC |
| 3718 | 4 | CRC32 (IEEE 802.3) of bytes 0–3717 |

Total: 3722 bytes. Versions 1 and 2 end after offset 3436 with their CRC (3441 bytes).

## Reading

- Zero length (a new plugin instance): first-run state, no message.
- Bad magic, bad CRC, truncation, or a version below 1: the blob is discarded, first-run state, display message `rE`. The standalone also renames the file to `state.bad`.
- Version 3: every field is read; out-of-range values are clamped to their ranges. A map entry becomes unassigned if its CC is reserved (0, 32, 64, 120–127), its control number is unknown, its mode is not one the control has, or a lower CC already has the control. In the map name, a character outside 0x20–0x7E becomes `?` and trailing spaces are removed.
- Version 2 (no controller map; written by 0.2.x): read as version 3, with the factory map `VSX-8 classic`, the fixed CC assignments of the versions that wrote it.
- Version 1 (the fields of version 2): read as version 2, then B6 of the 64 slots and both edit buffers is migrated as for version-1 files (SPEC §4.6): one of the 37 old VCO-2 RANGE snap bytes round(s × 255/36) becomes the new snap byte of the same s (R-E3); other values are kept.
- A newer version: versions only append fields to the version-1 prefix. The bank, both edit buffers and the performance settings are read from the prefix; the rest (last preset, settings and controller map) keep their current values; no message.

Panel transients (display messages, WRITE armed, split learn, a pending MIDI learn, a pending digit, held notes, Hold-sustained notes, the arpeggio note list) are not saved. Audio and MIDI devices are not in the blob: the standalone keeps them in JUCE's standalone properties file, the web page in IndexedDB under `vsx8/state/devices`.
