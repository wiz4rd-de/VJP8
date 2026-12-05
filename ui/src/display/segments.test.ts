// The display glyphs of SPEC §5.3 (part of AC-P3.1: the display as drawn).
import { describe, expect, it } from 'vitest';
import { segmentsOf } from './segments';

describe('AC-P3.1 display glyphs', () => {
  it('draws the §5.3 glyphs', () => {
    expect(segmentsOf('P')).toEqual(['a', 'b', 'e', 'f', 'g']);
    expect(segmentsOf('r')).toEqual(['e', 'g']);
    expect(segmentsOf('E')).toEqual(['a', 'd', 'e', 'f', 'g']);
    expect(segmentsOf('o')).toEqual(['c', 'd', 'e', 'g']);
    expect(segmentsOf('k')).toEqual(['a', 'c', 'e', 'f', 'g']);
    expect(segmentsOf('S')).toEqual(['a', 'c', 'd', 'f', 'g']);
    expect(segmentsOf('-')).toEqual(['g']);
    expect(segmentsOf('8').length).toBe(7);
    expect(segmentsOf('1')).toEqual(['b', 'c']);
    expect(segmentsOf('')).toEqual([]);
  });
});
