<script lang="ts">
  // A 4-position rotary selector (§5.2).
  import type { Control } from '../layout';
  import { byteOf, setByte, tip } from './controls.svelte';

  let { c }: { c: Control } = $props();
  const labels = $derived(c.positions ?? []);
  const pos = $derived(Math.max(0, Math.min(labels.length - 1, byteOf(c.binding!))));
  const angles = [-60, -20, 20, 60];

  function select(i: number) {
    setByte(c.binding!, Math.max(0, Math.min(labels.length - 1, i)));
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    select(pos + (e.deltaY < 0 ? 1 : -1));
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'ArrowUp') select(pos + 1);
    else if (e.key === 'ArrowDown') select(pos - 1);
    else return;
    e.preventDefault();
    e.stopPropagation();
  }
  const short = (s: string) => (s.length > 4 ? s.slice(0, 4) : s);
</script>

<div class="rotary" data-root={c.id} style="left:{c.x - 45}px; top:{c.y - 60}px">
  <div class="legend">{c.legend}</div>
  <div
    class="body"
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
    {#each labels as label, i}
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="pos" style="transform: rotate({angles[i]}deg) translateY(-29px) rotate({-angles[i]}deg)"
        onpointerdown={(e) => { e.preventDefault(); select(i); }}>{short(label)}</div>
    {/each}
    <svg width="44" height="44" viewBox="0 0 44 44" aria-hidden="true">
      <circle cx="22" cy="22" r="18" fill="#151413" stroke="#55524e" stroke-width="2" />
      <line x1="22" y1="22" x2="22" y2="6" stroke="var(--legend)" stroke-width="3" stroke-linecap="round"
        transform="rotate({angles[pos]} 22 22)" />
    </svg>
  </div>
</div>

<style>
  .rotary { position: absolute; width: 90px; display: flex; flex-direction: column; align-items: center; pointer-events: none; }
  .legend { height: 20px; font-size: 10px; font-weight: 600; text-align: center; line-height: 10px; display: flex;
    align-items: flex-end; justify-content: center; width: 90px; }
  .body { position: relative; width: 44px; height: 44px; margin-top: 34px; cursor: pointer; border-radius: 50%; pointer-events: auto; }
  .pos { position: absolute; left: 8px; top: 17px; width: 28px; text-align: center; font-size: 8px; color: var(--legend-dim); }
</style>
