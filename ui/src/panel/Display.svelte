<script lang="ts">
  // The 4-digit 7-segment display (§5.3), drawn from display/segments.ts.
  import { segmentsOf, type Segment } from '../display/segments';
  import type { Control } from '../layout';
  import { store } from '../store.svelte';
  import { tip } from './controls.svelte';

  let { c }: { c: Control } = $props();
  const lit = $derived(store.panelLit && !!store.view);
  const digits = $derived(lit ? store.view!.display.d : ['', '', '', '']);
  const dps = $derived(lit ? store.view!.display.dp : [false, false, false, false]);
  const msgTips: Record<string, string> = { Pr: 'MEMORY PROTECTED', Er: 'FILE ERROR', ok: 'WRITE COMPLETED', rE: 'STATE RESET' };
  const message = $derived(lit ? msgTips[store.view!.display.msg] ?? '' : '');

  // The display's tooltip: both halves in full; in WHOLE only the Upper half (§5.3).
  const tooltip = $derived.by(() => {
    const v = store.view;
    if (!v) return '';
    const half = (label: string, h: { slot: number; name: string; manual: boolean }) =>
      `${label} ${h.manual ? 'MANUAL' : `${Math.floor(h.slot / 8) + 1}${(h.slot % 8) + 1}`} ${h.name}`.trim();
    const up = half('UPPER', v.upper);
    return v.perf.keyMode === 2 ? up : `${up} · ${half('LOWER', v.lower)}`;
  });

  const SEG: Record<Segment, string> = {
    a: 'M4 2 L16 2 L14 4 L6 4 Z', b: 'M17 3 L17 15 L15 13 L15 5 Z', c: 'M17 17 L17 29 L15 27 L15 19 Z',
    d: 'M4 30 L16 30 L14 28 L6 28 Z', e: 'M3 17 L3 29 L5 27 L5 19 Z', f: 'M3 3 L3 15 L5 13 L5 5 Z',
    g: 'M4 16 L6 14.5 L14 14.5 L16 16 L14 17.5 L6 17.5 Z',
  };
  const ALL: Segment[] = ['a', 'b', 'c', 'd', 'e', 'f', 'g'];
</script>

<div class="display" data-root={c.id} style="left:{c.x - 65}px; top:{c.y - 8}px">
  <div class="window" role="img" aria-label={`${c.aria}: ${tooltip}`} data-control="display"
    onpointerenter={(e) => tip.show(() => tooltip, e.clientX, e.clientY)} onpointerleave={() => tip.hide()}>
    {#each [0, 1, 2, 3] as i}
      <svg class="digit" class:gap={i === 2} width="20" height="32" viewBox="0 0 22 32" data-digit={i} data-char={digits[i]} data-dp={dps[i] ? 1 : 0}>
        {#each ALL as s}
          <path d={SEG[s]} fill={segmentsOf(digits[i]).includes(s) ? 'var(--digit-on)' : 'var(--digit-off)'} />
        {/each}
        <circle cx="20" cy="29.5" r="1.6" fill={dps[i] ? 'var(--digit-on)' : 'var(--digit-off)'} />
      </svg>
    {/each}
  </div>
  <div class="pairs"><span>LOWER</span><span>UPPER</span></div>
  <div class="message" data-message={message}>{message}</div>
</div>

<style>
  .display { position: absolute; width: 130px; display: flex; flex-direction: column; align-items: center; }
  /* a recessed red window in a framed bezel, as on the hardware */
  .window { background: #0a0606; padding: 4px 6px; border-radius: 2px; display: flex; gap: 2px;
    box-shadow: inset 0 2px 4px #000, 0 0 0 2px #0c0c0c, 0 0 0 3px #55524d; }
  .digit.gap { margin-left: 8px; }
  .pairs { display: flex; justify-content: space-around; width: 110px; font-size: 9px; margin-top: 4px; color: var(--legend-dim); }
  .message { height: 10px; font-size: 9px; color: var(--legend); margin-top: 1px; }
</style>
