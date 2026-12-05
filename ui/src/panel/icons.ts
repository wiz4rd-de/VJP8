// Position icons (§14 visual details): waveforms on the rotary selectors and the envelope shape on the
// ENV-1 POLARITY switch, drawn as strokes in a 10 x 7 box. Their names stay in aria-valuetext.
export const ICONS: Record<string, string> = {
  sine: 'M0.5 3.5 C1.8 -0.6 3.7 -0.6 5 3.5 S8.2 7.6 9.5 3.5',
  saw: 'M0.5 6 L4.5 1 V6 L9.5 1 V6',
  square: 'M0.5 6 V1 H5 V6 H9.5 V1',
  pulse: 'M0.5 6 V1 H3 V6 H9.5 V1',
  triangle: 'M0.5 6 L2.8 1 L5 6 L7.2 1 L9.5 6',
  random: 'M0.5 4 H2.5 V1 H4.5 V5.5 H6.5 V2 H8.5 V6 H9.5',
  noise: 'M0.5 4 L1.5 1 L2.4 5.5 L3.3 2 L4.2 6 L5.1 1.2 L6 4.5 L6.9 2.2 L7.8 6 L8.7 2.8 L9.5 4',
  envNormal: 'M0.5 6.5 L2.5 0.5 L4.5 3.5 H7 L9.5 6.5',
  envInverted: 'M0.5 0.5 L2.5 6.5 L4.5 3.5 H7 L9.5 0.5',
};
