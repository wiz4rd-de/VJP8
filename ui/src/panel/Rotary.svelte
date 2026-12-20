<script lang="ts">
  // A 4-position rotary selector (§5.2): the positions sit on an arc above the dial, each a click
  // target with a short label or a waveform icon. The body is centred on c.x with its top at c.y.
  import { GEO, rotaryW, type Control } from '../layout';
  import { byteOf, setByte, tip } from './controls.svelte';
  import { ICONS } from './icons';

  let { c }: { c: Control } = $props();
  const labels = $derived(c.positions ?? []);
  const pos = $derived(Math.max(0, Math.min(labels.length - 1, byteOf(c.binding!))));
  const angles = GEO.rotAngles;
  const R = GEO.rotR, T = GEO.rotTarget, D = GEO.rotDial;
  const cx = rotaryW / 2;
  const cy = T.h / 2 + R * Math.cos((15 * Math.PI) / 180);  // the inner targets touch the top
  const h = Math.ceil(cy + D / 2);
  const at = (a: number) => ({ x: cx + R * Math.sin((a * Math.PI) / 180) - T.w / 2, y: cy - R * Math.cos((a * Math.PI) / 180) - T.h / 2 });

  function select(i: number) {
    setByte(c.binding!, Math.max(0, Math.min(labels.length - 1, i)));
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    const dy = e.deltaY || e.deltaX;  // Shift+wheel may arrive on the X axis
    if (dy) select(pos + (dy < 0 ? 1 : -1));
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'ArrowUp') select(pos + 1);
    else if (e.key === 'ArrowDown') select(pos - 1);
    else return;
    e.preventDefault();
    e.stopPropagation();
  }
</script>

<div class="rotary" data-root={c.id} style="left:{c.x - cx}px; top:{c.y}px; width:{rotaryW}px">
  <div class="legend" style="bottom:{h + GEO.legendGap}px">{c.lines}</div>
  <div
    class="body"
    style="width:{rotaryW}px; height:{h}px"
    role="slider"
    tabindex="0"
    aria-label={c.aria}
    aria-valuemin="0"
    aria-valuemax={labels.length - 1}
    aria-valuenow={pos}
    aria-valuetext={labels[pos]}
    data-control={c.id}
    onwheel={wheel}
    onkeydown={key}
    onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)}
    onpointerleave={() => tip.hide()}
  >
    <svg class="dial" width={D} height={D} viewBox="0 0 32 32" style="left:{cx - D / 2}px; top:{cy - D / 2}px" aria-hidden="true">
      <circle cx="16" cy="16" r="14.5" fill="#0b0b0b" stroke="#4d4a46" stroke-width="2.5" stroke-dasharray="1.4 1.5" />
      <circle cx="16" cy="16" r="11" fill="#161616" stroke="#2c2b2a" stroke-width="1" />
      <line x1="16" y1="16" x2="16" y2="3" stroke="var(--legend)" stroke-width="2.5" stroke-linecap="round"
        transform="rotate({angles[pos]} 16 16)" />
    </svg>
    {#each labels as label, i}
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="pos" class:on={i === pos} style="left:{at(angles[i]).x}px; top:{at(angles[i]).y}px; width:{T.w}px; height:{T.h}px"
        data-pos={label} onpointerdown={(e) => { e.preventDefault(); select(i); }}
        onpointerenter={(e) => tip.show(`${c.legend} ${label}`, e.clientX, e.clientY)}
        onpointerleave={(e) => {
          if ((e.currentTarget as HTMLElement).parentElement?.contains(e.relatedTarget as Node)) tip.show(c.legend, e.clientX, e.clientY);
        }}>
        {#if c.icons}
          <svg width={GEO.iconW} height="7" viewBox="0 0 10 7" aria-hidden="true"><path d={ICONS[c.icons[i]]} /></svg>
        {:else}{label}{/if}
      </div>
    {/each}
  </div>
</div>

<style>
  .rotary { position: absolute; pointer-events: none; }
  .legend { position: absolute; left: 50%; transform: translateX(-50%); font-size: 9px; font-weight: 600; line-height: 9px;
    text-align: center; white-space: pre; }
  .body { position: relative; cursor: pointer; pointer-events: auto; }
  .dial { position: absolute; pointer-events: none; }
  .pos { position: absolute; display: flex; align-items: center; justify-content: center; font-size: 7px;
    color: var(--legend-dim); }
  .pos.on { color: var(--legend); }
  .pos svg { fill: none; stroke: var(--legend-dim); stroke-width: 1.2; }
  .pos.on svg { stroke: var(--legend); }
</style>
