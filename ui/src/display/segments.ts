// 7-segment glyphs of the display (SPEC §5.3). Segments: a top, b upper right, c lower right,
// d bottom, e lower left, f upper left, g middle.
export type Segment = 'a' | 'b' | 'c' | 'd' | 'e' | 'f' | 'g';

export const GLYPHS: Record<string, Segment[]> = {
  '0': ['a', 'b', 'c', 'd', 'e', 'f'],
  '1': ['b', 'c'],
  '2': ['a', 'b', 'd', 'e', 'g'],
  '3': ['a', 'b', 'c', 'd', 'g'],
  '4': ['b', 'c', 'f', 'g'],
  '5': ['a', 'c', 'd', 'f', 'g'],
  '6': ['a', 'c', 'd', 'e', 'f', 'g'],
  '7': ['a', 'b', 'c'],
  '8': ['a', 'b', 'c', 'd', 'e', 'f', 'g'],
  '9': ['a', 'b', 'c', 'd', 'f', 'g'],
  P: ['a', 'b', 'e', 'f', 'g'],
  r: ['e', 'g'],
  E: ['a', 'd', 'e', 'f', 'g'],
  o: ['c', 'd', 'e', 'g'],
  k: ['a', 'c', 'e', 'f', 'g'],
  S: ['a', 'c', 'd', 'f', 'g'],
  '-': ['g'],
};

export function segmentsOf(ch: string): Segment[] {
  return GLYPHS[ch] ?? [];
}
