// §5.2: the boxes are where the spec puts them, and the packing keeps every box's controls in order
// and inside it (the rendered geometry is checked in the page by tests/e2e/layout.spec.ts).
import { describe, expect, it } from 'vitest';
import { SECTIONS } from './layout';

describe('§5.2 panel layout', () => {
  it('keeps the §5.2 boxes', () => {
    const boxes = Object.fromEntries(SECTIONS.map((s) => [s.id, [s.x, s.y, s.w, s.h]]));
    expect(boxes).toEqual({
      master: [20, 50, 190, 290], lfo: [218, 50, 120, 290], vcoMod: [346, 50, 200, 290], vco1: [554, 50, 140, 290],
      vco2: [702, 50, 230, 290], mixer: [940, 50, 70, 290], hpf: [1018, 50, 60, 290], vcf: [1086, 50, 250, 290],
      vca: [1344, 50, 90, 290], env1: [1442, 50, 190, 290], env2: [1640, 50, 160, 290],
      tune: [20, 350, 150, 90], arp: [178, 350, 256, 90], assign: [442, 350, 136, 90], hold: [586, 350, 76, 90],
      keyMode: [670, 350, 106, 90], panelMode: [784, 350, 76, 90], display: [868, 350, 150, 90],
      patch: [1026, 350, 286, 90], preset: [1320, 350, 316, 90], tape: [1644, 350, 156, 90],
      perfBox: [20, 450, 620, 180], right: [1500, 450, 300, 180],
    });
    expect(SECTIONS.find((s) => s.id === 'patch')!.legend).toBe('PATCH NUMBER 11–88');
  });

  it('places each box\'s controls left to right inside it', () => {
    for (const s of SECTIONS) {
      const xs = s.controls.map((c) => c.x);
      expect(xs, s.id).toEqual([...xs].sort((a, b) => a - b));
      expect(new Set(xs).size, s.id).toBe(xs.length);
      for (const x of xs) expect(x > s.x && x < s.x + s.w, s.id).toBe(true);
    }
  });

  it('shows tick numerals on the first slider of each run', () => {
    const nums = SECTIONS.find((s) => s.id === 'env1')!.controls.filter((c) => c.kind === 'slider').map((c) => !!c.nums);
    expect(nums).toEqual([true, false, false, false]);
  });
});
