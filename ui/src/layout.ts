// The front panel (SPEC §5.2): sections, controls, their bindings and ARIA names, in panel order
// (which is also the Tab order of R-U3: row 1 left to right, row 2, row 3).

export type Binding =
  | { k: 'byte'; f: number }                        // a patch byte of the panel half
  | { k: 'switch'; f: number }                      // a patch switch field of the panel half
  | { k: 'perf'; key: string }                      // a performance byte 0..255 (with tooltip text)
  | { k: 'perfChoice'; key: string; values: number[] };  // a performance choice

export type Kind = 'slider' | 'knob' | 'switch' | 'rotary' | 'button' | 'lever' | 'pad' | 'display' | 'text';

export interface Control {
  id: string;
  kind: Kind;
  legend: string;            // the panel legend
  aria: string;              // the ARIA name: legend with its section (R-U3)
  x: number;                 // centre x on the 1820 x 650 canvas
  y: number;                 // top y
  binding?: Binding;
  positions?: string[];      // switches: labels, top first; rotaries: labels clockwise
  values?: number[];         // switches: the field value of each position, top first
  detents?: number;          // knobs that snap (VCO-2 RANGE: 37)
  short?: boolean;           // sliders in the performance box (100 px)
  btn?: number;              // panel button id (core/panel/panel.h)
  led?: number;              // LED id lit on the button
  cap?: string;              // button cap colour token
  wide?: number;             // text buttons and the display: width
}

export interface Section {
  id: string;
  legend: string;            // header legend; '' for the unlabelled boxes
  x: number;
  y: number;
  w: number;
  h: number;
  controls: Control[];
}

// Button ids (core/panel/panel.h Button) and LED ids (Led).
export const BTN = {
  ARP_RANGE1: 0, ARP_UP: 4, ASSIGN_SOLO: 8, HOLD_LOWER: 12, HOLD_UPPER: 13, KEY_DUAL: 14, KEY_SPLIT: 15,
  KEY_WHOLE: 16, PANEL_LOWER: 17, PANEL_UPPER: 18, PATCH1: 19, MANUAL: 27, PRESET_A: 28, WRITE: 36, TUNE: 37,
  TAPE_SAVE: 38, TAPE_VERIFY: 39, TAPE_LOAD: 40,
} as const;
export const LED = {
  LFO_LOWER: 0, LFO_UPPER: 1, ARP_RANGE1: 2, ARP_UP: 6, ASSIGN_SOLO: 10, HOLD_LOWER: 14, HOLD_UPPER: 15,
  KEY_DUAL: 16, KEY_SPLIT: 17, KEY_WHOLE: 18, PANEL_LOWER: 19, PANEL_UPPER: 20, TUNE: 21, PATCH1: 22,
  MANUAL: 30, PRESET_A: 31, MEMORY_PROTECT: 39, WRITE: 40, DATA_CHECK: 41,
} as const;

const ROW1 = 50, ROW1H = 290, ROW2 = 350, ROW2H = 90, ROW3 = 450, ROW3H = 180;

// Spreads the controls of a section evenly across its width.
function spread(x: number, w: number, controls: Omit<Control, 'x'>[]): Control[] {
  const n = controls.length;
  return controls.map((c, i) => ({ ...c, x: Math.round(x + (w * (i + 0.5)) / n) } as Control));
}

function section(id: string, legend: string, x: number, y: number, w: number, h: number, controls: Omit<Control, 'x'>[]): Section {
  return { id, legend, x, y, w, h, controls: spread(x, w, controls) };
}

const sl = (id: string, sect: string, legend: string, f: number): Omit<Control, 'x'> => ({
  id, kind: 'slider', legend, aria: `${sect} ${legend}`.trim(), y: ROW1 + 68, binding: { k: 'byte', f },
});
const sw = (id: string, sect: string, legend: string, f: number, positions: string[], values: number[]): Omit<Control, 'x'> => ({
  id, kind: 'switch', legend, aria: `${sect} ${legend}`.trim(), y: ROW1 + 120, binding: { k: 'switch', f }, positions, values,
});
const rot = (id: string, sect: string, legend: string, f: number, positions: string[]): Omit<Control, 'x'> => ({
  id, kind: 'rotary', legend, aria: `${sect} ${legend}`.trim(), y: ROW1 + 130, binding: { k: 'switch', f }, positions,
  values: positions.map((_, i) => i),
});
const kn = (id: string, aria: string, legend: string, binding: Binding, y = ROW1 + 110, detents?: number): Omit<Control, 'x'> => ({
  id, kind: 'knob', legend, aria, y, binding, detents,
});
const bt = (id: string, sect: string, legend: string, btn: number, led: number, cap: string): Omit<Control, 'x'> => ({
  id, kind: 'button', legend, aria: `${sect} ${legend}`.trim(), y: ROW2 + 40, btn, led, cap,
});

export const SECTIONS: Section[] = [
  // Row 1, synthesizer (y = 50, h = 290)
  section('master', '', 20, ROW1, 190, ROW1H, [
    kn('volume', 'VOLUME', 'VOLUME', { k: 'perf', key: 'volume' }, ROW1 + 60),
    kn('balance', 'BALANCE', 'BALANCE', { k: 'perf', key: 'balance' }, ROW1 + 60),
    { id: 'arpRate', kind: 'slider', legend: 'ARPEGGIO RATE', aria: 'ARPEGGIO RATE', y: ROW1 + 68, binding: { k: 'perf', key: 'arpRate' } },
    { id: 'arpClock', kind: 'switch', legend: 'INT/EXT', aria: 'ARPEGGIO INT/EXT', y: ROW1 + 120,
      binding: { k: 'perfChoice', key: 'arpClock', values: [0, 1] }, positions: ['INT', 'EXT'], values: [0, 1] },
  ]),
  section('lfo', 'LFO', 218, ROW1, 120, ROW1H, [
    sl('lfoRate', 'LFO', 'RATE', 0),
    sl('lfoDelay', 'LFO', 'DELAY TIME', 1),
    rot('lfoWave', 'LFO', 'WAVE FORM', 24, ['SINE', 'SAW', 'SQUARE', 'RANDOM']),
  ]),
  section('vcoMod', 'VCO MODULATOR', 346, ROW1, 200, ROW1H, [
    sl('vcoLfo', 'VCO MODULATOR', 'LFO MOD', 2),
    sl('vcoEnv', 'VCO MODULATOR', 'ENV MOD', 3),
    sw('modDest', 'VCO MODULATOR', 'VCO-1 / BOTH / VCO-2', 25, ['VCO-1', 'BOTH', 'VCO-2'], [0, 1, 2]),
    sl('pwm', 'VCO MODULATOR', 'PULSE WIDTH MOD', 4),
    sw('pwmMode', 'VCO MODULATOR', 'LFO / MANUAL / ENV-1', 26, ['LFO', 'MANUAL', 'ENV-1'], [0, 1, 2]),
  ]),
  section('vco1', 'VCO-1', 554, ROW1, 140, ROW1H, [
    sl('xmod', 'VCO-1', 'CROSS MOD', 5),
    rot('vco1Range', 'VCO-1', 'RANGE', 27, ["16'", "8'", "4'", "2'"]),
    rot('vco1Wave', 'VCO-1', 'WAVEFORM', 28, ['TRIANGLE', 'SAW', 'PULSE', 'SQUARE']),
  ]),
  section('vco2', 'VCO-2', 702, ROW1, 230, ROW1H, [
    sw('sync', 'VCO-2', 'SYNC', 29, ['ON', 'OFF'], [1, 0]),
    sw('vco2Mode', 'VCO-2', 'NORMAL / LOW FREQ', 30, ['NORMAL', 'LOW FREQ'], [0, 1]),
    kn('vco2Range', 'VCO-2 RANGE', 'RANGE', { k: 'byte', f: 6 }, ROW1 + 110, 37),
    kn('vco2Fine', 'VCO-2 FINE TUNE', 'FINE TUNE', { k: 'byte', f: 7 }),
    rot('vco2Wave', 'VCO-2', 'WAVEFORM', 31, ['SINE', 'SAW', 'PULSE', 'NOISE']),
  ]),
  section('mixer', '', 940, ROW1, 70, ROW1H, [kn('mix', 'SOURCE MIX', 'SOURCE MIX', { k: 'byte', f: 8 })]),
  section('hpf', 'HPF', 1018, ROW1, 60, ROW1H, [sl('hpf', 'HPF', 'CUTOFF FREQ', 9)]),
  section('vcf', 'VCF', 1086, ROW1, 250, ROW1H, [
    sl('vcfFreq', 'VCF', 'CUTOFF FREQ', 10),
    sl('vcfRes', 'VCF', 'RES', 11),
    sw('vcfSlope', 'VCF', 'SLOPE', 32, ['-12 dB/OCT', '-24 dB/OCT'], [0, 1]),
    sl('vcfEnv', 'VCF', 'ENV MOD', 12),
    sw('vcfEnvSel', 'VCF', 'ENV-1 / ENV-2', 33, ['ENV-1', 'ENV-2'], [0, 1]),
    sl('vcfLfo', 'VCF', 'LFO MOD', 13),
    sl('vcfKf', 'VCF', 'KEY FOLLOW', 14),
  ]),
  section('vca', 'VCA', 1344, ROW1, 90, ROW1H, [
    sl('vcaLevel', 'VCA', 'LEVEL', 15),
    sw('vcaLfo', 'VCA', 'LFO MOD', 34, ['3', '2', '1', '0'], [3, 2, 1, 0]),
  ]),
  section('env1', 'ENV-1', 1442, ROW1, 190, ROW1H, [
    sl('env1A', 'ENV-1', 'A', 16), sl('env1D', 'ENV-1', 'D', 17), sl('env1S', 'ENV-1', 'S', 18), sl('env1R', 'ENV-1', 'R', 19),
    sw('env1Kf', 'ENV-1', 'KEY FOLLOW', 35, ['ON', 'OFF'], [1, 0]),
    sw('env1Pol', 'ENV-1', 'POLARITY', 36, ['NORMAL', 'INVERTED'], [0, 1]),
  ]),
  section('env2', 'ENV-2', 1640, ROW1, 160, ROW1H, [
    sl('env2A', 'ENV-2', 'A', 20), sl('env2D', 'ENV-2', 'D', 21), sl('env2S', 'ENV-2', 'S', 22), sl('env2R', 'ENV-2', 'R', 23),
    sw('env2Kf', 'ENV-2', 'KEY FOLLOW', 37, ['ON', 'OFF'], [1, 0]),
  ]),

  // Row 2, buttons and display (y = 350, h = 90)
  section('tune', '', 20, ROW2, 150, ROW2H, [
    kn('masterTune', 'MASTER TUNE', 'MASTER TUNE', { k: 'perf', key: 'tune' }, ROW2 + 26),
    bt('tuneBtn', '', 'TUNE', BTN.TUNE, LED.TUNE, 'red'),
  ]),
  section('arp', 'ARPEGGIO', 178, ROW2, 256, ROW2H, [
    ...[1, 2, 3, 4].map((r, i) => bt(`arpRange${r}`, 'ARPEGGIO RANGE', String(r), BTN.ARP_RANGE1 + i, LED.ARP_RANGE1 + i, 'yellow')),
    ...['UP', 'DOWN', 'U&D', 'RANDOM'].map((m, i) => bt(`arpMode${i}`, 'ARPEGGIO MODE', m, BTN.ARP_UP + i, LED.ARP_UP + i, 'orange')),
  ]),
  section('assign', 'ASSIGN MODE', 442, ROW2, 136, ROW2H,
    ['SOLO', 'UNISON', 'POLY 1', 'POLY 2'].map((m, i) => bt(`assign${i}`, 'ASSIGN MODE', m, BTN.ASSIGN_SOLO + i, LED.ASSIGN_SOLO + i, 'white'))),
  section('hold', 'HOLD', 586, ROW2, 76, ROW2H, [
    bt('holdLower', 'HOLD', 'LOWER', BTN.HOLD_LOWER, LED.HOLD_LOWER, 'green'),
    bt('holdUpper', 'HOLD', 'UPPER', BTN.HOLD_UPPER, LED.HOLD_UPPER, 'green'),
  ]),
  section('keyMode', 'KEY MODE', 670, ROW2, 106, ROW2H, [
    bt('keyDual', 'KEY MODE', 'DUAL', BTN.KEY_DUAL, LED.KEY_DUAL, 'blue'),
    bt('keySplit', 'KEY MODE', 'SPLIT', BTN.KEY_SPLIT, LED.KEY_SPLIT, 'blue'),
    bt('keyWhole', 'KEY MODE', 'WHOLE', BTN.KEY_WHOLE, LED.KEY_WHOLE, 'blue'),
  ]),
  section('panelMode', 'PANEL MODE', 784, ROW2, 76, ROW2H, [
    bt('panelLower', 'PANEL MODE', 'LOWER', BTN.PANEL_LOWER, LED.PANEL_LOWER, 'navy'),
    bt('panelUpper', 'PANEL MODE', 'UPPER', BTN.PANEL_UPPER, LED.PANEL_UPPER, 'navy'),
  ]),
  section('display', 'PATCH NUMBER', 868, ROW2, 150, ROW2H, [
    { id: 'display', kind: 'display', legend: 'PATCH NUMBER', aria: 'PATCH NUMBER display', y: ROW2 + 28, wide: 130 },
  ]),
  section('patch', 'PATCH NUMBER 11-88', 1026, ROW2, 286, ROW2H, [
    ...[1, 2, 3, 4, 5, 6, 7, 8].map((n, i) => bt(`patch${n}`, 'PATCH NUMBER', String(n), BTN.PATCH1 + i, LED.PATCH1 + i, 'white')),
    bt('manual', '', 'MANUAL', BTN.MANUAL, LED.MANUAL, 'green'),
  ]),
  section('preset', 'PATCH PRESET', 1320, ROW2, 316, ROW2H, [
    ...'ABCDEFGH'.split('').map((p, i) => bt(`preset${p}`, 'PATCH PRESET', p, BTN.PRESET_A + i, LED.PRESET_A + i, 'yellow')),
    { id: 'memProtectLed', kind: 'text', legend: 'MEMORY PROTECT', aria: 'MEMORY PROTECT', y: ROW2 + 40, led: LED.MEMORY_PROTECT },
    bt('write', '', 'WRITE', BTN.WRITE, LED.WRITE, 'red'),
  ]),
  section('tape', 'TAPE MEMORY', 1644, ROW2, 156, ROW2H, [
    bt('tapeSave', 'TAPE MEMORY', 'SAVE', BTN.TAPE_SAVE, -1, 'grey'),
    bt('tapeVerify', 'TAPE MEMORY', 'VERIFY', BTN.TAPE_VERIFY, -1, 'grey'),
    bt('tapeLoad', 'TAPE MEMORY', 'LOAD', BTN.TAPE_LOAD, -1, 'grey'),
    { id: 'dataCheckLed', kind: 'text', legend: 'DATA CHECK', aria: 'DATA CHECK', y: ROW2 + 40, led: LED.DATA_CHECK },
  ]),

  // Row 3 (y = 450, h = 180)
  section('perfBox', '', 20, ROW3, 620, ROW3H, [
    ...[['bendVco1Sw', 'VCO-1 BEND'], ['bendVco2Sw', 'VCO-2 BEND'], ['bendVcfSw', 'VCF BEND'], ['modVcoSw', 'VCO MOD'], ['modVcfSw', 'VCF MOD']]
      .map(([key, legend]) => ({ id: key, kind: 'switch' as const, legend, aria: legend, y: ROW3 + 50,
        binding: { k: 'perfChoice' as const, key, values: [0, 1] }, positions: ['ON', 'OFF'], values: [1, 0] })),
    ...[['bendVco', 'BEND VCO'], ['bendVcf', 'BEND VCF'], ['modVco', 'LFO MOD VCO'], ['modVcf', 'LFO MOD VCF']]
      .map(([key, legend]) => ({ id: key, kind: 'slider' as const, legend, aria: legend, y: ROW3 + 44, short: true,
        binding: { k: 'perf' as const, key } })),
    kn('modRise', 'LFO MOD RISE TIME', 'LFO MOD RISE TIME', { k: 'perf', key: 'modRise' }, ROW3 + 64),
    { id: 'pad', kind: 'pad', legend: 'LFO MODULATION', aria: 'LFO MODULATION', y: ROW3 + 56 },
    kn('porta', 'PORTAMENTO', 'PORTAMENTO', { k: 'perf', key: 'portaTime' }, ROW3 + 64),
    { id: 'portaMode', kind: 'switch', legend: 'PORTAMENTO MODE', aria: 'PORTAMENTO MODE', y: ROW3 + 50,
      binding: { k: 'perfChoice', key: 'portaMode', values: [0, 1, 2] }, positions: ['UPPER ONLY', 'OFF', 'ON'], values: [0, 1, 2] },
    { id: 'lever', kind: 'lever', legend: 'BENDER', aria: 'BENDER', y: ROW3 + 70 },
  ]),
  section('right', '', 1500, ROW3, 300, ROW3H, [
    { id: 'bank', kind: 'button', legend: 'BANK', aria: 'BANK', y: ROW3 + 40, wide: 90 },
    { id: 'settings', kind: 'button', legend: 'SETTINGS', aria: 'SETTINGS', y: ROW3 + 40, wide: 90 },
  ]),
];

export const CANVAS = { w: 1820, h: 650 };
export const OVERLAY = { w: 960, h: 520 };

// A display-ready note name for the split point (C4 = 60).
export function noteName(n: number): string {
  const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
  return `${names[n % 12]}${Math.floor(n / 12) - 1}`;
}
