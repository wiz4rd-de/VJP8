// The panel's geometry probe (R-U1, §5.2): every control's interactive areas and text, and the
// pairs of different controls that intersect. Runs in the page.
export interface Piece { root: string; kind: 'hit' | 'text'; x: number; y: number; w: number; h: number; what: string }

export function probePanel(): { pieces: Piece[]; overlaps: string[]; misses: string[] } {
  const pieces: Piece[] = [];
  const rootOf = (el: Element) => (el.closest('[data-root]') as HTMLElement | null)?.dataset.root ?? '';
  const panel = document.querySelector('.panel')!;
  const isHit = (el: Element) => {
    const cs = getComputedStyle(el);
    return cs.pointerEvents !== 'none' && (el.matches('[data-control], [role="button"], button, .hit, .pos, .surface, .track, .dial, .cap'));
  };
  for (const el of panel.querySelectorAll('[data-root] *, [data-root]')) {
    if (isHit(el)) {
      const r = el.getBoundingClientRect();
      if (r.width > 0 && r.height > 0)
        pieces.push({ root: rootOf(el), kind: 'hit', x: r.x, y: r.y, w: r.width, h: r.height, what: el.className || el.tagName });
    }
    for (const n of el.childNodes) {
      if (n.nodeType !== Node.TEXT_NODE || !n.textContent?.trim()) continue;
      const range = document.createRange();
      range.selectNodeContents(n);
      for (const r of range.getClientRects())
        if (r.width > 0) pieces.push({ root: rootOf(el), kind: 'text', x: r.x, y: r.y, w: r.width, h: r.height, what: n.textContent.trim() });
    }
  }
  const overlaps: string[] = [];
  const hitTol = 0, textTol = 0.5;
  for (let i = 0; i < pieces.length; i++)
    for (let j = i + 1; j < pieces.length; j++) {
      const a = pieces[i], b = pieces[j];
      if (a.root === b.root) continue;
      const t = a.kind === 'text' || b.kind === 'text' ? textTol : hitTol;
      if (a.x + a.w - t > b.x && b.x + b.w - t > a.x && a.y + a.h - t > b.y && b.y + b.h - t > a.y)
        overlaps.push(`${a.root}:${a.kind}:${a.what} x ${b.root}:${b.kind}:${b.what}`);
    }
  // a click at the centre of each interactive area reaches that control
  const misses: string[] = [];
  for (const p of pieces) {
    if (p.kind !== 'hit') continue;
    const el = document.elementFromPoint(p.x + p.w / 2, p.y + p.h / 2);
    if (!el || rootOf(el) !== p.root) misses.push(`${p.root}:${p.what} -> ${el ? rootOf(el) || el.className : 'nothing'}`);
  }
  return { pieces, overlaps, misses };
}
