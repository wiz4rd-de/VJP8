// AC-U3.1 contrast script over theme.css: the R-U3 text/background pairs reach 4.5:1.
import { describe, expect, it } from 'vitest';
import fs from 'node:fs';
import path from 'node:path';

function tokens(): Record<string, string> {
  const css = fs.readFileSync(path.resolve(__dirname, 'theme.css'), 'utf8');
  const out: Record<string, string> = {};
  for (const m of css.matchAll(/--([a-z-]+):\s*(#[0-9A-Fa-f]{6})/g)) out[m[1]] = m[2];
  return out;
}
function luminance(hex: string): number {
  const c = [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255);
  const lin = c.map((v) => (v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)));
  return 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2];
}
export function contrast(a: string, b: string): number {
  const [l1, l2] = [luminance(a), luminance(b)].sort((x, y) => y - x);
  return (l1 + 0.05) / (l2 + 0.05);
}

describe('AC-U3.1 contrast of the R-U3 pairs', () => {
  it('the badges and the status line of learn mode reach 4.5:1 (R-U5)', () => {
    const t = tokens();
    for (const [fg, bg] of [['legend', 'tooltip'], ['legend-dim', 'tooltip'], ['header-text', 'accent'], ['legend', 'panel'], ['legend-dim', 'panel']])
      expect(contrast(t[fg], t[bg]), `${fg} on ${bg}`).toBeGreaterThanOrEqual(4.5);
  });

  it('overlay text and tooltip text reach 4.5:1', () => {
    const t = tokens();
    expect(t.legend).toBe('#ECE8DC');
    expect(contrast(t.legend, t.overlay)).toBeGreaterThanOrEqual(4.5);
    expect(contrast(t.legend, t.tooltip)).toBeGreaterThanOrEqual(4.5);
  });
});
