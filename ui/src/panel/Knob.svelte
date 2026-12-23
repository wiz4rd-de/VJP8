<script lang="ts">
  import { GEO, type Control } from '../layout';
  import { learn, onLearnStart } from '../midi/learn.svelte';
  import { byteOf, flushNow, gesture, rangeByte, rangePos, sendTyped, setByte, textOf, tip, tooltipFor } from './controls.svelte';

  let { c }: { c: Control } = $props();
  const detented = $derived(c.detents === 37);
  let local = $state<number | null>(null);
  let editing = $state(false);
  let draft = $state('');
  const byte = $derived(local ?? byteOf(c.binding!));
  const angle = $derived(-135 + (270 * byte) / 255);
  let startY = 0, startVal = 0, fine = false, el: HTMLDivElement;

  // In positions for VCO-2 RANGE (1 per 5 px), in bytes for every other knob (1 per px).
  const val = (b: number) => (detented ? rangePos(b) : b);
  const toByte = (v: number) => (detented ? rangeByte(Math.max(0, Math.min(36, v))) : Math.max(0, Math.min(255, v)));

  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    el.focus();
    el.setPointerCapture(e.pointerId);
    startY = e.clientY;
    startVal = val(byte);
    fine = e.ctrlKey || e.metaKey;
    local = byte;
    gesture(c.binding!, true);
    setByte(c.binding!, byte);
    e.preventDefault();
  }
  function move(e: PointerEvent) {
    if (local === null) return;
    const fineNow = e.ctrlKey || e.metaKey;
    if (fineNow !== fine) {
      startY = e.clientY;
      startVal = val(local);
      fine = fineNow;
    }
    const dy = startY - e.clientY;
    const steps = detented ? Math.trunc(dy / 5) : Math.trunc(fine ? dy / 4 : dy);
    const b = toByte(startVal + steps);
    if (b !== local) {
      local = b;
      setByte(c.binding!, b);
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
    const d = (dy < 0 ? 1 : -1) * (!detented && e.shiftKey ? 10 : 1);
    setByte(c.binding!, toByte(val(byte) + d));
  }
  function key(e: KeyboardEvent) {
    if (editing) return;
    const step = e.shiftKey && !detented ? 10 : 1;
    let v = val(byte);
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') v += step;
    else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') v -= step;
    else if (e.key === 'Home') v = 0;
    else if (e.key === 'End') v = detented ? 36 : 255;
    else return;
    e.preventDefault();
    e.stopPropagation();
    setByte(c.binding!, toByte(v));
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

<!-- The dial is centred on c.x with its top at c.y; the legend sits above it. -->
<div class="knob" data-root={c.id} style="left:{c.x - 20}px; top:{c.y}px">
  <div class="legend" style="bottom:{40 + GEO.legendGap}px">{c.lines}</div>
  <div
    bind:this={el}
    class="dial"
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
    <svg width="40" height="40" viewBox="0 0 40 40" aria-hidden="true">
      <circle cx="20" cy="20" r="18.5" fill="#0b0b0b" stroke="#4d4a46" stroke-width="2.5" stroke-dasharray="1.4 1.5" />
      <circle cx="20" cy="20" r="14" fill="#161616" stroke="#2c2b2a" stroke-width="1" />
      <line x1="20" y1="20" x2="20" y2="4" stroke="var(--legend)" stroke-width="2.5" stroke-linecap="round"
        transform="rotate({angle} 20 20)" />
    </svg>
  </div>
  {#if editing}
    <input class="typed" bind:value={draft} use:focusInput onkeydown={commit} onblur={() => (editing = false)} aria-label="{c.aria} value" />
  {/if}
</div>

<style>
  .knob { position: absolute; width: 40px; height: 40px; pointer-events: none; }
  .legend { position: absolute; left: 50%; transform: translateX(-50%); font-size: 9px; font-weight: 600; line-height: 9px;
    text-align: center; white-space: pre; }
  .dial { width: 40px; height: 40px; cursor: ns-resize; touch-action: none; border-radius: 50%; pointer-events: auto; }
  .typed { position: absolute; top: 44px; left: -10px; width: 60px; font: inherit; font-size: 13px; z-index: 5;
    background: var(--tooltip); color: var(--legend); border: 1px solid var(--legend); pointer-events: auto; }
</style>
