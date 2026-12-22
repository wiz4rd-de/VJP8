# Source mix review (December 21, 2026)

How the original's SOURCE MIX knob sets the two VCO levels. PDF pages "p.N" are those of the JP-8 Service Notes, 2nd edition. Every gain is calculated from schematic values; none was measured on an instrument.

## Signal path

1. **Firmware v3.2:** SOURCE MIX is pot index 6, sent as one unmodified byte (FW 0369-0375, 0AC4-0AD2). There is no complement or second value.
2. **Module controller (p.13, p.14):** one sample-and-hold per half (IC29, C37, IC18), 0 to 5 V, then R100 1 kOhm and C15 10 uF to the SOURCE MIX line.
3. **VCO LEVEL shaper (p.13 early, p.46 revised):** IC2 (4558) with D1 and D2 (1S2473). One half inverts, with an offset from -15 V, and drives LM-23 "VCO1 LEVEL"; the other is non-inverting and drives LM-25 "VCO2 LEVEL". Above its break point each half loses about two thirds of its slope.
4. **Voice board (p.15, p.16):** each line feeds its own common-base PNP through 22 kOhm and a 10 kOhm trimmer (VR13A, VR15A), which sets a BA662. Both outputs add in IC24 (TP-4).

| Part | Role | OPH123 (early) | OPH123A (S/N 202100 up) |
| --- | --- | --- | --- |
| R19 / R18 / R17 | VCO-1 half: input / to -15 V / feedback | 47k / 150k / 68k | 39k / 120k / 56k |
| R16 / R14 | D1 network: output / to -15 V | 22k / 100k | 27k / 150k |
| R20 / R21 | VCO-2 half: input / reference | 10k / 1M to -15 V | 330k / 47k to ground |
| R24 / R23 | VCO-2 half: to ground / feedback | 47k / 22k | 12k / 120k |
| R25 / R26 | D2 network: output / to -15 V | "100" (no multiplier printed) / 100k | 39k / 220k |

Roland revised the values (p.48, item 9) so that the knob's centre gives the two VCOs the same level and turning it either way changes the volume alike.

## Result

VCO-1 / VCO-2, each relative to its own end stop (calibration 12 trims both ends to 10 Vp-p, p.31):

| Knob | Revised board | Early board | VSX-8 up to 0.2.3 |
| --- | --- | --- | --- |
| 2.5 | 0.85 / 0.28 | 0.88 / 0.19 | 0.71 / 0.15 |
| 5 | 0.69 / 0.69 | 0.68 / 0.46 | 0.43 / 0.43 |
| 7.5 | 0.32 / 0.86 | 0.25 / 0.73 | 0.15 / 0.71 |

VSX-8 follows the revised board (R-E6). With its own control stage (R-E16) it comes out at 0.85 / 0.28, 0.68 / 0.68 and 0.30 / 0.85.

## Open

- No measurement of a real unit was found. On a revised board IC2 pins 1 and 7 should read about 3.24 V and 3.28 V at the knob's centre, on an early one about 3.30 V and 2.69 V.
- The diode and transistor models are generic. With 5 % resistors, 90 % of units should land between about 0.64 and 0.70 per VCO at the centre.
- Not modelled: with both VCOs at the centre, coincident peaks reach about 13.8 V at IC24, near its limit on +/-15 V, so the original may clip briefly there.
