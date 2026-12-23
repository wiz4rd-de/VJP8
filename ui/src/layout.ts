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
  // Filled in by section(): the legend as shown (wrapped lines, '' for none), switch position labels
  // as shown and their width, rotary and switch position icons, and slider tick numerals.
  lines?: string;
  marks?: string[];
  markW?: number;
  icons?: string[];
  nums?: boolean;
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
// Rows 1 and 3 put every legend in one band above a common baseline; the controls start at it.
const BASE1 = ROW1 + 90, BASE3 = ROW3 + 36;

// Text metrics: advance widths of Barlow Condensed 600 in em (measured in Chromium and WebKit), so
// the packing below knows how wide each legend and position label is.
const EM: Record<string, number> = {
  A: 0.46, B: 0.46, C: 0.46, D: 0.47, E: 0.44, F: 0.42, G: 0.46, H: 0.48, I: 0.22, J: 0.44, K: 0.48, L: 0.42,
  M: 0.54, N: 0.51, O: 0.47, P: 0.46, Q: 0.46, R: 0.46, S: 0.43, T: 0.45, U: 0.48, V: 0.47, W: 0.67, X: 0.46,
  Y: 0.46, Z: 0.41, ' ': 0.2, '-': 0.33, '/': 0.39, "'": 0.15, '&': 0.58, '.': 0.21, '−': 0.44, '–': 0.38,
};
export const textW = (s: string, px: number) => Math.max(0, ...s.split('\n').map((l) =>
  [...l].reduce((w, ch) => w + (/[0-9]/.test(ch) ? 0.48 : EM[ch] ?? 0.5), 0) * px));
// Greedy word wrap at `max` px; returns the lines joined with \n.
function wrap(s: string, px: number, max: number): string {
  const lines: string[] = [];
  for (const word of s.split(' ')) {
    const last = lines[lines.length - 1];
    if (last !== undefined && textW(`${last} ${word}`, px) <= max) lines[lines.length - 1] = `${last} ${word}`;
    else lines.push(word);
  }
  return lines.join('\n');
}

// Sizes shared with the control components (px).
export const GEO = {
  legendPx: 9,          // legends: font size and line height
  legendGap: 3,         // between a legend's last line and the control's top
  wrapAt: 30,           // legends wrap at this width
  markPx: 7,            // switch position labels, rotary labels and slider numerals
  numGap: 1,            // between slider numerals and the track
  pitch: 16,            // switch position pitch
  rotR: 25,             // rotary: radius of the position ring
  rotAngles: [-45, -15, 15, 45],
  rotTarget: { w: 11, h: 10 },
  rotDial: 32,
  iconW: 10,
  minGap: 2,            // the smallest gap the packing accepts between two controls
};
export const rotaryW = Math.ceil(2 * (GEO.rotR * Math.sin(Math.PI / 4) + GEO.rotTarget.w / 2));
// The height of the rotary's body: the inner position targets touch its top.
export const rotaryCy = GEO.rotTarget.h / 2 + GEO.rotR * Math.cos((15 * Math.PI) / 180);
export const rotaryH = Math.ceil(rotaryCy + GEO.rotDial / 2);
export const switchW = (c: Control) => 2 + 14 + 3 + (c.markW ?? 0) + 2;

// The top of a control's CC badge in learn mode (R-U5; 20 x 12 px, centred on x): on the lower half of a
// button's cap, 3 px below every other control.
export function badgeTop(c: Control): number {
  const height = { slider: c.short ? 100 : 180, knob: 40, switch: (c.values?.length ?? 0) * GEO.pitch + 4, rotary: rotaryH,
    pad: 48, lever: 46 } as Partial<Record<Kind, number>>;
  return c.kind === 'button' ? c.y + 5 : c.y + (height[c.kind] ?? 0) + 3;
}

type Draft = Omit<Control, 'x'>;

// The horizontal extents of a control around its x: the body (interactive areas and labels) and the
// legend, which sits in its own band above the body, so only legends meet legends and bodies bodies.
function extents(c: Draft | Control): { bl: number; br: number; ll: number; lr: number } {
  const leg = c.kind === 'button' || c.kind === 'text' || c.kind === 'display' ? 0 : textW(c.lines ?? '', GEO.legendPx) / 2;
  let bl = 0, br = 0;
  switch (c.kind) {
    case 'slider': bl = 10 + (c.nums ? GEO.numGap + textW('10', GEO.markPx) : 0); br = 10; break;
    case 'knob': bl = br = 20; break;
    case 'switch': bl = br = switchW(c as Control) / 2; break;
    case 'rotary': bl = br = rotaryW / 2; break;
    case 'button': bl = br = c.wide ? c.wide / 2 : Math.max(12, textW(c.legend, 9) / 2); break;
    case 'text': bl = br = textW(c.lines ?? c.legend, 9) / 2; break;
    case 'display': bl = br = (c.wide ?? 0) / 2; break;
    case 'pad': bl = br = 24; break;
    case 'lever': bl = br = 60; break;
  }
  return { bl, br, ll: leg, lr: leg };
}

// Packs the controls of a box left to right in their §5.2 order: each neighbour pair is as far apart
// as their bodies and legends need, and the space left over is shared out evenly between the gaps
// (the box edges included). The box positions and widths themselves are §5.2's.
function pack(x: number, w: number, controls: Draft[]): Control[] {
  const ex = controls.map(extents);
  const n = controls.length;
  const need = [Math.max(ex[0].bl, ex[0].ll)];
  for (let i = 1; i < n; i++) need.push(Math.max(ex[i - 1].br + ex[i].bl, ex[i - 1].lr + ex[i].ll));
  need.push(Math.max(ex[n - 1].br, ex[n - 1].lr));
  const inner = w - 2;  // inside the 1 px border
  const slack = (inner - need.reduce((a, b) => a + b, 0)) / (n + 1);
  if (slack < GEO.minGap) throw new Error(`layout: the controls of the box at x = ${x} need ${-slack + GEO.minGap} px more`);
  let pos = x + 1;
  return controls.map((c, i) => {
    pos += slack + need[i];
    return { ...c, x: Math.round(pos) } as Control;
  });
}

function section(id: string, legend: string, x: number, y: number, w: number, h: number, controls: Draft[]): Section {
  // Display texts: wrapped legends (none on switches whose legend only lists their positions),
  // position labels and their width, and tick numerals on the first slider of each run of sliders.
  const drafts = controls.map((c, i): Draft => {
    const d: Draft = { ...c };
    const posList = (c.positions ?? []).join('/').replace(/\s+/g, '');
    if (d.lines === undefined)
      d.lines = c.kind === 'switch' && c.legend.replace(/\s+/g, '') === posList ? '' : wrap(c.legend, GEO.legendPx, GEO.wrapAt);
    if (c.kind === 'switch') {
      d.marks ??= (c.positions ?? []).map((p) => wrap(p, GEO.markPx, 18));
      d.markW = c.icons ? GEO.iconW + 2 : Math.ceil(Math.max(...d.marks.map((m) => textW(m, GEO.markPx))));
    }
    if (c.kind === 'slider') {
      const prev = controls[i - 1];
      d.nums = !(prev && prev.kind === 'slider' && !!prev.short === !!c.short);
    }
    return d;
  });
  return { id, legend, x, y, w, h, controls: pack(x, w, drafts) };
}

const sl = (id: string, sect: string, legend: string, f: number): Draft => ({
  id, kind: 'slider', legend, aria: `${sect} ${legend}`.trim(), y: BASE1, binding: { k: 'byte', f },
});
const sw = (id: string, sect: string, legend: string, f: number, positions: string[], values: number[], extra: Partial<Draft> = {}): Draft => ({
  id, kind: 'switch', legend, aria: `${sect} ${legend}`.trim(), y: BASE1, binding: { k: 'switch', f }, positions, values, ...extra,
});
const rot = (id: string, sect: string, legend: string, f: number, positions: string[], icons?: string[]): Draft => ({
  id, kind: 'rotary', legend, aria: `${sect} ${legend}`.trim(), y: BASE1, binding: { k: 'switch', f }, positions,
  values: positions.map((_, i) => i), icons,
});
const kn = (id: string, aria: string, legend: string, binding: Binding, y = BASE1, detents?: number): Draft => ({
  id, kind: 'knob', legend, aria, y, binding, detents,
});
const bt = (id: string, sect: string, legend: string, btn: number, led: number, cap: string): Draft => ({
  id, kind: 'button', legend, aria: `${sect} ${legend}`.trim(), y: ROW2 + 40, btn, led, cap,
});

export const SECTIONS: Section[] = [
  // Row 1, synthesizer (y = 50, h = 290)
  section('master', '', 20, ROW1, 190, ROW1H, [
    kn('volume', 'VOLUME', 'VOLUME', { k: 'perf', key: 'volume' }),
    kn('balance', 'BALANCE', 'BALANCE', { k: 'perf', key: 'balance' }),
    { id: 'arpRate', kind: 'slider', legend: 'ARPEGGIO RATE', aria: 'ARPEGGIO RATE', y: BASE1, binding: { k: 'perf', key: 'arpRate' } },
    { id: 'arpClock', kind: 'switch', legend: 'INT/EXT', aria: 'ARPEGGIO INT/EXT', y: BASE1,
      binding: { k: 'perfChoice', key: 'arpClock', values: [0, 1] }, positions: ['INT', 'EXT'], values: [0, 1] },
  ]),
  section('lfo', 'LFO', 218, ROW1, 120, ROW1H, [
    sl('lfoRate', 'LFO', 'RATE', 0),
    sl('lfoDelay', 'LFO', 'DELAY TIME', 1),
    rot('lfoWave', 'LFO', 'WAVE FORM', 24, ['SINE', 'SAW', 'SQUARE', 'RANDOM'], ['sine', 'saw', 'square', 'random']),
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
    rot('vco1Wave', 'VCO-1', 'WAVEFORM', 28, ['TRIANGLE', 'SAW', 'PULSE', 'SQUARE'], ['triangle', 'saw', 'pulse', 'square']),
  ]),
  section('vco2', 'VCO-2', 702, ROW1, 230, ROW1H, [
    sw('sync', 'VCO-2', 'SYNC', 29, ['ON', 'OFF'], [1, 0]),
    sw('vco2Mode', 'VCO-2', 'NORMAL / LOW FREQ', 30, ['NORMAL', 'LOW FREQ'], [0, 1]),
    kn('vco2Range', 'VCO-2 RANGE', 'RANGE', { k: 'byte', f: 6 }, BASE1, 37),
    kn('vco2Fine', 'VCO-2 FINE TUNE', 'FINE TUNE', { k: 'byte', f: 7 }),
    rot('vco2Wave', 'VCO-2', 'WAVEFORM', 31, ['SINE', 'SAW', 'PULSE', 'NOISE'], ['sine', 'saw', 'pulse', 'noise']),
  ]),
  section('mixer', '', 940, ROW1, 70, ROW1H, [kn('mix', 'SOURCE MIX', 'SOURCE MIX', { k: 'byte', f: 8 })]),
  section('hpf', 'HPF', 1018, ROW1, 60, ROW1H, [sl('hpf', 'HPF', 'CUTOFF FREQ', 9)]),
  section('vcf', 'VCF', 1086, ROW1, 250, ROW1H, [
    sl('vcfFreq', 'VCF', 'CUTOFF FREQ', 10),
    sl('vcfRes', 'VCF', 'RES', 11),
    sw('vcfSlope', 'VCF', 'SLOPE', 32, ['-12 dB/OCT', '-24 dB/OCT'], [0, 1], { marks: ['−12\ndB/OCT', '−24\ndB/OCT'] }),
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
    sw('env1Pol', 'ENV-1', 'POLARITY', 36, ['NORMAL', 'INVERTED'], [0, 1], { icons: ['envNormal', 'envInverted'] }),
  ]),
  section('env2', 'ENV-2', 1640, ROW1, 160, ROW1H, [
    sl('env2A', 'ENV-2', 'A', 20), sl('env2D', 'ENV-2', 'D', 21), sl('env2S', 'ENV-2', 'S', 22), sl('env2R', 'ENV-2', 'R', 23),
    sw('env2Kf', 'ENV-2', 'KEY FOLLOW', 37, ['ON', 'OFF'], [1, 0]),
  ]),

  // Row 2, buttons and display (y = 350, h = 90)
  section('tune', '', 20, ROW2, 150, ROW2H, [
    kn('masterTune', 'MASTER TUNE', 'MASTER TUNE', { k: 'perf', key: 'tune' }, ROW2 + 30),
    bt('tuneBtn', '', 'TUNE', BTN.TUNE, LED.TUNE, 'red'),
  ]),
  section('arp', 'ARPEGGIO', 178, ROW2, 256, ROW2H, [
    ...[1, 2, 3, 4].map((r, i) => bt(`arpRange${r}`, 'ARPEGGIO RANGE', String(r), BTN.ARP_RANGE1 + i, LED.ARP_RANGE1 + i, 'orange')),
    ...['UP', 'DOWN', 'U&D', 'RANDOM'].map((m, i) => bt(`arpMode${i}`, 'ARPEGGIO MODE', m, BTN.ARP_UP + i, LED.ARP_UP + i, 'yellow')),
  ]),
  section('assign', 'ASSIGN MODE', 442, ROW2, 136, ROW2H,
    ['SOLO', 'UNISON', 'POLY 1', 'POLY 2'].map((m, i) => bt(`assign${i}`, 'ASSIGN MODE', m, BTN.ASSIGN_SOLO + i, LED.ASSIGN_SOLO + i, 'white'))),
  section('hold', 'HOLD', 586, ROW2, 76, ROW2H, [
    bt('holdLower', 'HOLD', 'LOWER', BTN.HOLD_LOWER, LED.HOLD_LOWER, 'green'),
    bt('holdUpper', 'HOLD', 'UPPER', BTN.HOLD_UPPER, LED.HOLD_UPPER, 'green'),
  ]),
  section('keyMode', 'KEY MODE', 670, ROW2, 106, ROW2H, [
    bt('keyDual', 'KEY MODE', 'DUAL', BTN.KEY_DUAL, LED.KEY_DUAL, 'teal'),
    bt('keySplit', 'KEY MODE', 'SPLIT', BTN.KEY_SPLIT, LED.KEY_SPLIT, 'teal'),
    bt('keyWhole', 'KEY MODE', 'WHOLE', BTN.KEY_WHOLE, LED.KEY_WHOLE, 'teal'),
  ]),
  section('panelMode', 'PANEL MODE', 784, ROW2, 76, ROW2H, [
    bt('panelLower', 'PANEL MODE', 'LOWER', BTN.PANEL_LOWER, LED.PANEL_LOWER, 'blue'),
    bt('panelUpper', 'PANEL MODE', 'UPPER', BTN.PANEL_UPPER, LED.PANEL_UPPER, 'blue'),
  ]),
  section('display', 'PATCH NUMBER', 868, ROW2, 150, ROW2H, [
    { id: 'display', kind: 'display', legend: 'PATCH NUMBER', aria: 'PATCH NUMBER display', y: ROW2 + 28, wide: 130 },
  ]),
  section('patch', 'PATCH NUMBER 11–88', 1026, ROW2, 286, ROW2H, [
    ...[1, 2, 3, 4, 5, 6, 7, 8].map((n, i) => bt(`patch${n}`, 'PATCH NUMBER', String(n), BTN.PATCH1 + i, LED.PATCH1 + i, 'white')),
    bt('manual', '', 'MANUAL', BTN.MANUAL, LED.MANUAL, 'green'),
  ]),
  section('preset', 'PATCH PRESET', 1320, ROW2, 316, ROW2H, [
    ...'ABCDEFGH'.split('').map((p, i) => bt(`preset${p}`, 'PATCH PRESET', p, BTN.PRESET_A + i, LED.PRESET_A + i, i < 4 ? 'yellow' : 'orange')),
    { id: 'memProtectLed', kind: 'text', legend: 'MEMORY PROTECT', aria: 'MEMORY PROTECT', y: ROW2 + 40, led: LED.MEMORY_PROTECT },
    bt('write', '', 'WRITE', BTN.WRITE, LED.WRITE, 'red'),
  ]),
  section('tape', 'TAPE MEMORY', 1644, ROW2, 156, ROW2H, [
    bt('tapeSave', 'TAPE MEMORY', 'SAVE', BTN.TAPE_SAVE, -1, 'teal'),
    bt('tapeVerify', 'TAPE MEMORY', 'VERIFY', BTN.TAPE_VERIFY, -1, 'teal'),
    bt('tapeLoad', 'TAPE MEMORY', 'LOAD', BTN.TAPE_LOAD, -1, 'teal'),
    { id: 'dataCheckLed', kind: 'text', legend: 'DATA CHECK', aria: 'DATA CHECK', y: ROW2 + 40, led: LED.DATA_CHECK },
  ]),

  // Row 3 (y = 450, h = 180)
  section('perfBox', '', 20, ROW3, 620, ROW3H, [
    ...[['bendVco1Sw', 'VCO-1 BEND'], ['bendVco2Sw', 'VCO-2 BEND'], ['bendVcfSw', 'VCF BEND'], ['modVcoSw', 'VCO MOD'], ['modVcfSw', 'VCF MOD']]
      .map(([key, legend]) => ({ id: key, kind: 'switch' as const, legend, aria: legend, y: BASE3,
        binding: { k: 'perfChoice' as const, key, values: [0, 1] }, positions: ['ON', 'OFF'], values: [1, 0] })),
    ...[['bendVco', 'BEND VCO'], ['bendVcf', 'BEND VCF'], ['modVco', 'LFO MOD VCO'], ['modVcf', 'LFO MOD VCF']]
      .map(([key, legend]) => ({ id: key, kind: 'slider' as const, legend, aria: legend, y: BASE3, short: true,
        binding: { k: 'perf' as const, key } })),
    kn('modRise', 'LFO MOD RISE TIME', 'LFO MOD RISE TIME', { k: 'perf', key: 'modRise' }, BASE3),
    { id: 'pad', kind: 'pad', legend: 'LFO MODULATION', aria: 'LFO MODULATION', y: BASE3 },
    kn('porta', 'PORTAMENTO', 'PORTAMENTO', { k: 'perf', key: 'portaTime' }, BASE3),
    { id: 'portaMode', kind: 'switch', legend: 'PORTAMENTO MODE', aria: 'PORTAMENTO MODE', y: BASE3,
      binding: { k: 'perfChoice', key: 'portaMode', values: [0, 1, 2] }, positions: ['UPPER ONLY', 'OFF', 'ON'], values: [0, 1, 2] },
    { id: 'lever', kind: 'lever', legend: 'BENDER', aria: 'BENDER', y: BASE3 },
  ]),
  section('right', '', 1500, ROW3, 300, ROW3H, [
    { id: 'bank', kind: 'button', legend: 'BANK', aria: 'BANK', y: ROW3 + 40, wide: 80 },
    { id: 'settings', kind: 'button', legend: 'SETTINGS', aria: 'SETTINGS', y: ROW3 + 40, wide: 80 },
    { id: 'midi', kind: 'button', legend: 'MIDI', aria: 'MIDI', y: ROW3 + 40, wide: 80 },
  ]),
];

export const CANVAS = { w: 1820, h: 650 };
export const OVERLAY = { w: 960, h: 520 };

// A display-ready note name for the split point (C4 = 60).
export function noteName(n: number): string {
  const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
  return `${names[n % 12]}${Math.floor(n / 12) - 1}`;
}
