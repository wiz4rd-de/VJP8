<script lang="ts">
  // The LFO MODULATION pad (§5.2, R-E12): held from mouse-down until mouse-up anywhere, window
  // blur or editor close; with keyboard focus, Enter holds it while Enter is down.
  import { send } from '../bridge';
  import type { Control } from '../layout';
  import { store } from '../store.svelte';
  import { tip } from './controls.svelte';

  let { c }: { c: Control } = $props();
  let mouse = false;
  let enter = false;

  function down(e: PointerEvent) {
    if (e.button !== 0) return;
    e.preventDefault();
    mouse = true;
    void send({ t: 'pad', src: 0, on: true });
  }
  export function release() {
    if (mouse) {
      mouse = false;
      void send({ t: 'pad', src: 0, on: false });
    }
    if (enter) {
      enter = false;
      void send({ t: 'pad', src: 1, on: false });
    }
  }
  function key(e: KeyboardEvent) {
    if (e.key !== 'Enter' || e.repeat) return;
    e.preventDefault();
    if (!enter) {
      enter = true;
      void send({ t: 'pad', src: 1, on: true });
    }
  }
  function keyup(e: KeyboardEvent) {
    if (e.key === 'Enter' && enter) {
      enter = false;
      void send({ t: 'pad', src: 1, on: false });
    }
  }
</script>

<svelte:window onpointerup={() => { if (mouse) { mouse = false; void send({ t: 'pad', src: 0, on: false }); } }} onblur={release} />

<div class="pad" data-root={c.id} style="left:{c.x - 36}px; top:{c.y - 30}px">
  <div class="legend">{c.legend}</div>
  <div class="surface" class:held={store.view?.pad} role="button" tabindex="0" aria-label={c.aria}
    aria-pressed={store.view?.pad ? 'true' : 'false'} data-control="pad"
    onpointerdown={down} onkeydown={key} onkeyup={keyup}
    onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)} onpointerleave={() => tip.hide()}></div>
</div>

<style>
  .pad { position: absolute; width: 72px; display: flex; flex-direction: column; align-items: center;  pointer-events: none; }
  .legend { font-size: 10px; font-weight: 600; height: 22px; text-align: center; line-height: 10px; }
  .surface { width: 56px; height: 56px; border-radius: 6px; background: #3a3836; cursor: pointer; pointer-events: auto;
    box-shadow: inset 0 -3px 0 rgba(0,0,0,0.4); }
  .surface.held { background: #57524c; }
</style>
