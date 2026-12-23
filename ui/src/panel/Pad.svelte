<script lang="ts">
  // The LFO MODULATION pad (§5.2, R-E12): held from mouse-down until mouse-up anywhere, window
  // blur or editor close; with keyboard focus, Enter holds it while Enter is down.
  import { send } from '../bridge';
  import { GEO, type Control } from '../layout';
  import { learn, onLearnStart } from '../midi/learn.svelte';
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
  onLearnStart(release);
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

<div class="pad" data-root={c.id} style="left:{c.x - 24}px; top:{c.y}px">
  <div class="legend" style="bottom:{48 + GEO.legendGap}px">{c.lines}</div>
  <div class="surface" class:held={store.view?.pad} role="button" tabindex="0" aria-label={c.aria} aria-describedby={learn.badgeId(c.id)}
    aria-pressed={store.view?.pad ? 'true' : 'false'} data-control="pad"
    onpointerdown={down} onkeydown={key} onkeyup={keyup}
    onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)} onpointerleave={() => tip.hide()}></div>
</div>

<style>
  .pad { position: absolute; width: 48px; height: 48px; pointer-events: none; }
  .legend { position: absolute; left: 50%; transform: translateX(-50%); font-size: 9px; font-weight: 600; line-height: 9px;
    text-align: center; white-space: pre; }
  .surface { width: 48px; height: 48px; border-radius: 6px; background: #3a3836; cursor: pointer; pointer-events: auto;
    box-shadow: inset 0 -3px 0 rgba(0,0,0,0.4); }
  .surface.held { background: #57524c; }
</style>
