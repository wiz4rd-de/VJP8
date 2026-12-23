<script lang="ts">
  import { GEO, type Control } from '../layout';
  import { learn, onLearnStart } from '../midi/learn.svelte';
  import { byteOf, flushNow, gesture, sendTyped, setByte, textOf, tip, tooltipFor } from './controls.svelte';

  let { c }: { c: Control } = $props();
  const height = $derived(c.short ? 100 : 180);
  let local = $state<number | null>(null);
  let editing = $state(false);
  let draft = $state('');
  const byte = $derived(local ?? byteOf(c.binding!));
  let startY = 0, startByte = 0, fine = false, el: HTMLDivElement;

  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    el.focus();
    el.setPointerCapture(e.pointerId);
    startY = e.clientY;
    startByte = byte;
    fine = e.ctrlKey || e.metaKey;
    local = byte;
    gesture(c.binding!, true);
    setByte(c.binding!, byte);  // a mouse-down is panel input, also without movement
    e.preventDefault();
  }
  function move(e: PointerEvent) {
    if (local === null) return;
    const fineNow = e.ctrlKey || e.metaKey;
    if (fineNow !== fine) {  // re-anchor when Ctrl/Cmd changes mid-drag
      startY = e.clientY;
      startByte = local;
      fine = fineNow;
    }
    const dy = startY - e.clientY;
    const v = Math.max(0, Math.min(255, startByte + Math.trunc(fine ? dy / 4 : dy)));
    if (v !== local) {
      local = v;
      setByte(c.binding!, v);
    }
  }
  function up() {
    if (local === null) return;
    flushNow();
    gesture(c.binding!, false);
    local = null;
  }
  onLearnStart(() => {
    up();
    editing = false;
  });
  function wheel(e: WheelEvent) {
    e.preventDefault();
    const dy = e.deltaY || e.deltaX;  // Shift+wheel may arrive on the X axis
    if (!dy) return;
    const d = (dy < 0 ? 1 : -1) * (e.shiftKey ? 10 : 1);
    setByte(c.binding!, Math.max(0, Math.min(255, byte + d)));
  }
  function key(e: KeyboardEvent) {
    if (editing) return;
    let v = byte;
    const step = e.shiftKey ? 10 : 1;
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') v += step;
    else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') v -= step;
    else if (e.key === 'Home') v = 0;
    else if (e.key === 'End') v = 255;
    else return;
    e.preventDefault();
    e.stopPropagation();
    setByte(c.binding!, Math.max(0, Math.min(255, v)));
  }
  function edit() {
    draft = textOf(c.binding!).v;
    editing = true;
  }
  function commit(e: KeyboardEvent) {
    e.stopPropagation();
    if (e.key === 'Enter') {
      sendTyped(c.binding!, draft);
      editing = false;
      el.focus();
    } else if (e.key === 'Escape') {
      editing = false;
      el.focus();
    }
  }
  function focusInput(node: HTMLInputElement) {
    node.focus();
    node.select();
  }
</script>

<!-- The track is centred on c.x with its top at c.y; the legend sits above it, the tick numerals
     (first slider of a run) to its left, and the ticks inside the track on both sides of the groove. -->
<div class="slider" data-root={c.id} style="left:{c.x - 10}px; top:{c.y}px; height:{height}px">
  <div class="legend" style="bottom:{height + GEO.legendGap}px">{c.lines}</div>
  {#if c.nums}
    {#each [0, 5, 10] as n}
      <div class="num" style="top:{(height - 12) * (1 - n / 10) + 6 - 4}px; right:{20 + GEO.numGap}px">{n}</div>
    {/each}
  {/if}
  <div
    bind:this={el}
    class="track"
    style="height:{height}px"
    role="slider"
    tabindex="0"
    aria-label={c.aria}
    aria-describedby={learn.badgeId(c.id)}
    aria-valuemin="0"
    aria-valuemax="255"
    aria-valuenow={byte}
    aria-valuetext={textOf(c.binding!).v}
    data-control={c.id}
    onpointerdown={down}
    onpointermove={move}
    onpointerup={up}
    onpointercancel={up}
    onlostpointercapture={up}
    onwheel={wheel}
    onkeydown={key}
    ondblclick={edit}
    onpointerenter={(e) => tip.show(() => tooltipFor(c), e.clientX, e.clientY)}
    onpointerleave={() => tip.hide()}
  >
    {#each Array(11) as _, i}
      <div class="tick" class:major={i % 5 === 0} style="top:{(height - 12) * (1 - i / 10) + 6}px"></div>
    {/each}
    <div class="groove"></div>
    <div class="cap" style="top:{(height - 12) * (1 - byte / 255)}px"></div>
  </div>
  {#if editing}
    <input class="typed" bind:value={draft} use:focusInput onkeydown={commit} onblur={() => (editing = false)} aria-label="{c.aria} value" />
  {/if}
</div>

<style>
  .slider { position: absolute; width: 20px; pointer-events: none; }
  .legend { position: absolute; left: 50%; transform: translateX(-50%); font-size: 9px; font-weight: 600; line-height: 9px;
    text-align: center; white-space: pre; color: var(--legend); }
  .num { position: absolute; font-size: 7px; line-height: 8px; text-align: right; color: var(--legend-dim); }
  .track { position: relative; width: 20px; cursor: ns-resize; touch-action: none; pointer-events: auto; }
  .groove { position: absolute; left: 8px; top: 0; bottom: 0; width: 4px; background: var(--slider-track); border-radius: 2px;
    box-shadow: 0 0 0 1px #3b3936; }
  /* a black cap with a white index line, as on the hardware */
  .cap { position: absolute; left: 0; width: 20px; height: 12px; background: var(--slider-cap); border-radius: 2px;
    background-image: linear-gradient(to bottom, #3a3938, #1a1a1a 40%, #0c0c0c); box-shadow: 0 1px 2px #000, inset 0 0 0 1px #444; }
  .cap::after { content: ''; position: absolute; left: 1px; right: 1px; top: 5px; height: 2px; background: var(--legend); }
  /* the tick scale 0-10: one mark on each side of the groove */
  .tick { position: absolute; left: 2px; width: 16px; height: 1px;
    background: linear-gradient(to right, var(--legend-dim) 0 3px, transparent 3px 13px, var(--legend-dim) 13px); }
  .tick.major { left: 0; width: 20px;
    background: linear-gradient(to right, var(--legend-dim) 0 5px, transparent 5px 15px, var(--legend-dim) 15px); }
  .typed { position: absolute; top: 70px; left: -20px; width: 60px; font: inherit; font-size: 13px; z-index: 5;
    background: var(--tooltip); color: var(--legend); border: 1px solid var(--legend); pointer-events: auto; }
</style>
