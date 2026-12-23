<script lang="ts">
  // A vertical slide switch with n positions (§5.2), top position first. The body is centred on c.x
  // with its top at c.y; the legend (if any) sits above it.
  import { GEO, switchW, type Control } from '../layout';
  import { learn } from '../midi/learn.svelte';
  import { byteOf, setByte, tip } from './controls.svelte';
  import { ICONS } from './icons';

  let { c }: { c: Control } = $props();
  const values = $derived(c.values ?? []);
  const n = $derived(values.length);
  const pos = $derived(Math.max(0, values.indexOf(byteOf(c.binding!))));
  const pitch = GEO.pitch;
  const w = $derived(switchW(c));

  function select(i: number) {
    setByte(c.binding!, values[Math.max(0, Math.min(n - 1, i))]);
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    const dy = e.deltaY || e.deltaX;  // Shift+wheel may arrive on the X axis
    if (dy) select(pos + (dy < 0 ? -1 : 1));
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'ArrowUp') select(pos - 1);
    else if (e.key === 'ArrowDown') select(pos + 1);
    else return;
    e.preventDefault();
    e.stopPropagation();
  }
</script>

<div class="switch" data-root={c.id} style="left:{c.x - w / 2}px; top:{c.y}px; width:{w}px">
  {#if c.lines}<div class="legend" style="bottom:{n * pitch + 4 + GEO.legendGap}px">{c.lines}</div>{/if}
  <div
    class="body"
    style="width:{w}px; height:{n * pitch + 4}px"
    role="slider"
    tabindex="0"
    aria-label={c.aria}
    aria-describedby={learn.badgeId(c.id)}
    aria-valuemin="0"
    aria-valuemax={n - 1}
    aria-valuenow={pos}
    aria-valuetext={c.positions?.[pos]}
    data-control={c.id}
    onwheel={wheel}
    onkeydown={key}
    onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)}
    onpointerleave={() => tip.hide()}
  >
    <div class="slot" style="height:{n * pitch}px"></div>
    <div class="lever" style="top:{pos * pitch + 4}px"></div>
    {#each values as _, i}
      <div class="label" style="top:{i * pitch + 2}px; height:{pitch}px; width:{c.markW}px">
        {#if c.icons}
          <svg width={GEO.iconW} height="7" viewBox="0 0 10 7" aria-hidden="true"><path d={ICONS[c.icons[i]]} /></svg>
        {:else}{c.marks?.[i]}{/if}
      </div>
      <!-- svelte-ignore a11y_click_events_have_key_events -->
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="hit" style="top:{i * pitch + 2}px; height:{pitch}px" onpointerdown={(e) => { e.preventDefault(); select(i); }}></div>
    {/each}
  </div>
</div>

<style>
  .switch { position: absolute; pointer-events: none; }
  .legend { position: absolute; left: 50%; transform: translateX(-50%); font-size: 9px; font-weight: 600; line-height: 9px;
    text-align: center; white-space: pre; }
  .body { position: relative; cursor: pointer; pointer-events: auto; }
  .slot { position: absolute; left: 2px; top: 2px; width: 14px; background: var(--slider-track); border-radius: 3px; }
  .lever { position: absolute; left: 3px; width: 12px; height: 12px; border-radius: 2px; background: var(--switch); }
  .label { position: absolute; left: 19px; display: flex; align-items: center; font-size: 7px; line-height: 7.5px;
    color: var(--legend-dim); white-space: pre; }
  .label svg { fill: none; stroke: var(--legend-dim); stroke-width: 1.2; }
  .hit { position: absolute; left: 0; right: 0; }
</style>
