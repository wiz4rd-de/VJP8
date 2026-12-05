<script lang="ts">
  // The BENDER lever (R-U1): mouse-down anywhere on it starts a horizontal drag, full deflection at
  // +-60 px from the mouse-down point; it springs back to centre on release.
  import { send } from '../bridge';
  import type { Control } from '../layout';
  import { store } from '../store.svelte';
  import { tip } from './controls.svelte';

  let { c }: { c: Control } = $props();
  let dragging = $state<number | null>(null);
  let startX = 0;
  let keyDir = 0;
  const value = $derived(dragging ?? store.view?.lever ?? 0);

  function set(v: number, drag: boolean) {
    void send({ t: 'lever', v, drag, panel: drag });
  }
  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    startX = e.clientX;
    dragging = 0;
    set(0, true);
    e.preventDefault();
  }
  function move(e: PointerEvent) {
    if (dragging === null) return;
    const v = Math.max(-1, Math.min(1, (e.clientX - startX) / 60));
    if (v !== dragging) {
      dragging = v;
      set(v, true);
    }
  }
  export function release() {
    if (dragging === null) return;
    dragging = null;
    set(0, false);  // springs back to centre
  }
  function key(e: KeyboardEvent) {
    const d = e.key === 'ArrowLeft' ? -1 : e.key === 'ArrowRight' ? 1 : 0;
    if (!d) return;
    e.preventDefault();
    e.stopPropagation();
    if (keyDir !== d) {
      keyDir = d;
      void send({ t: 'lever', v: d, drag: false, panel: true });
    }
  }
  function keyup(e: KeyboardEvent) {
    if ((e.key === 'ArrowLeft' && keyDir === -1) || (e.key === 'ArrowRight' && keyDir === 1)) {
      keyDir = 0;
      void send({ t: 'lever', v: 0, drag: false, panel: false });
    }
  }
</script>

<svelte:window onblur={release} onpointerup={release} />

<div class="lever" data-root={c.id} style="left:{c.x - 60}px; top:{c.y - 20}px">
  <div class="legend">{c.legend}</div>
  <div class="track" role="slider" tabindex="0" aria-label={c.aria} aria-valuemin="-1" aria-valuemax="1"
    aria-valuenow={Math.round(value * 100) / 100} data-control="lever" data-value={value}
    onpointerdown={down} onpointermove={move} onpointerup={release} onpointercancel={release}
    onkeydown={key} onkeyup={keyup}
    onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)} onpointerleave={() => tip.hide()}>
    <div class="stick" style="transform: translateX({value * 44}px)"></div>
  </div>
</div>

<style>
  .lever { position: absolute; width: 120px; display: flex; flex-direction: column; align-items: center;  pointer-events: none; }
  .legend { font-size: 11px; font-weight: 600; height: 14px; }
  .track { position: relative; width: 120px; height: 46px; background: #151413; border-radius: 6px; cursor: ew-resize;
    touch-action: none; box-shadow: inset 0 2px 3px #000; pointer-events: auto; }
  .stick { position: absolute; left: 52px; top: 4px; width: 16px; height: 38px; background: var(--slider-cap); border-radius: 4px; }
</style>
