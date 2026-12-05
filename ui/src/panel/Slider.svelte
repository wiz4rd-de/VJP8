<script lang="ts">
  import type { Control } from '../layout';
  import { byteOf, flushNow, sendTyped, setByte, textOf, tip, tooltipFor } from './controls.svelte';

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
    local = null;
  }
  function wheel(e: WheelEvent) {
    e.preventDefault();
    const d = (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 10 : 1);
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

<div class="slider" data-root={c.id} style="left:{c.x - 20}px; top:{c.y - 22}px; height:{height + 40}px">
  <div class="legend">{c.legend}</div>
  <div
    bind:this={el}
    class="track"
    style="height:{height}px"
    role="slider"
    tabindex="0"
    aria-label={c.aria}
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
      <div class="tick" class:major={i % 5 === 0} style="top:{(height - 12) * (1 - i / 10) + 6}px">{#if i % 5 === 0}<span>{i}</span>{/if}</div>
    {/each}
    <div class="groove"></div>
    <div class="cap" style="top:{(height - 12) * (1 - byte / 255)}px"></div>
  </div>
  {#if editing}
    <input class="typed" bind:value={draft} use:focusInput onkeydown={commit} onblur={() => (editing = false)} aria-label="{c.aria} value" />
  {/if}
</div>

<style>
  .slider { position: absolute; width: 40px; display: flex; flex-direction: column; align-items: center;  pointer-events: none; }
  .legend { height: 20px; font-size: 10px; font-weight: 600; text-align: center; line-height: 10px;
    color: var(--legend); white-space: normal; width: 40px; display: flex; align-items: flex-end; justify-content: center; }
  .track { position: relative; width: 20px; margin-top: 2px; cursor: ns-resize; touch-action: none; pointer-events: auto; }
  .groove { position: absolute; left: 8px; top: 0; bottom: 0; width: 4px; background: var(--slider-track); border-radius: 2px; }
  .cap { position: absolute; left: 0; width: 20px; height: 12px; background: var(--slider-cap); border-radius: 2px;
    box-shadow: inset 0 -2px 0 rgba(0,0,0,0.35); }
  .cap::after { content: ''; position: absolute; left: 2px; right: 2px; top: 5px; height: 2px; background: #333; }
  .tick { position: absolute; left: -6px; width: 4px; height: 1px; background: var(--legend-dim); }
  .tick.major { left: -8px; width: 6px; }
  .tick span { position: absolute; right: 8px; top: -5px; font-size: 8px; color: var(--legend-dim); }
  .typed { position: absolute; top: 70px; left: -10px; width: 60px; font: inherit; font-size: 13px; z-index: 5;
    background: var(--tooltip); color: var(--legend); border: 1px solid var(--legend); pointer-events: auto; }
</style>
