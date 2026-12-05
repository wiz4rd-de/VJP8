<script lang="ts">
  // A vertical slide switch with n positions (§5.2), top position first.
  import type { Control } from '../layout';
  import { byteOf, setByte, tip } from './controls.svelte';

  let { c }: { c: Control } = $props();
  const values = $derived(c.values ?? []);
  const n = $derived(values.length);
  const pos = $derived(Math.max(0, values.indexOf(byteOf(c.binding!))));
  const pitch = 16;

  function select(i: number) {
    setByte(c.binding!, values[Math.max(0, Math.min(n - 1, i))]);
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    select(pos + (e.deltaY < 0 ? -1 : 1));
  }
  function key(e: KeyboardEvent) {
    if (e.key === 'ArrowUp') select(pos - 1);
    else if (e.key === 'ArrowDown') select(pos + 1);
    else return;
    e.preventDefault();
    e.stopPropagation();
  }
</script>

<div class="switch" data-root={c.id} style="left:{c.x - 24}px; top:{c.y - 40}px">
  <div class="legend">{c.legend}</div>
  <div
    class="body"
    role="slider"
    tabindex="0"
    aria-label={c.aria}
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
    <div class="slot" style="height:{n * pitch}px">
      {#each values as _, i}
        <!-- svelte-ignore a11y_click_events_have_key_events -->
        <!-- svelte-ignore a11y_no_static_element_interactions -->
        <div class="hit" style="top:{i * pitch}px; height:{pitch}px" onpointerdown={(e) => { e.preventDefault(); select(i); }}></div>
      {/each}
      <div class="lever" style="top:{pos * pitch + 2}px"></div>
    </div>
    <div class="labels">
      {#each c.positions ?? [] as label, i}
        <div class="label" style="top:{i * pitch}px; height:{pitch}px">{label}</div>
      {/each}
    </div>
  </div>
</div>

<style>
  .switch { position: absolute; width: 48px; display: flex; flex-direction: column; align-items: center;  pointer-events: none; }
  .legend { height: 22px; font-size: 9px; font-weight: 600; text-align: center; line-height: 9px; display: flex;
    align-items: flex-end; justify-content: center; width: 52px; }
  .body { position: relative; display: flex; gap: 4px; margin-top: 4px; cursor: pointer; padding: 2px; pointer-events: auto; }
  .slot { position: relative; width: 14px; background: var(--slider-track); border-radius: 3px; }
  .hit { position: absolute; left: -4px; width: 46px; }
  .lever { position: absolute; left: 1px; width: 12px; height: 12px; border-radius: 2px; background: var(--switch);
    pointer-events: none; }
  .labels { position: relative; width: 30px; }
  .label { position: absolute; left: 0; font-size: 8px; display: flex; align-items: center; color: var(--legend-dim);
    white-space: nowrap; pointer-events: none; }
</style>
