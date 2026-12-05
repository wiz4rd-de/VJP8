<script lang="ts">
  // A colour-coded panel button with its LED (§5.2, §11).
  import { send } from '../bridge';
  import type { Control } from '../layout';
  import { BTN } from '../layout';
  import { store } from '../store.svelte';
  import { tip } from './controls.svelte';

  let { c, onaction }: { c: Control; onaction?: (id: string) => void } = $props();
  const disabled = $derived(c.btn === BTN.PANEL_LOWER && store.view?.perf.keyMode === 2);
  const lit = $derived(c.led !== undefined && c.led >= 0 && store.led(c.led));
  const tooltip = $derived(
    disabled ? 'Not available in WHOLE' : c.btn === BTN.KEY_SPLIT ? 'SPLIT (Shift+click: learn the split point)' : c.aria,
  );

  function press(shift: boolean) {
    if (disabled) return;  // the disabled control does nothing and is not panel input (§5.2)
    void send({ t: 'btn', b: c.btn, shift });
    onaction?.(c.id);
  }
  // Enter activates; Space too while keyboard play is off (with play on, Space is the hold pedal, R-K2).
  const playOn = $derived(store.view?.settings.keyboardPlay !== 0);
  function key(e: KeyboardEvent) {
    if ((e.key === 'Enter' || (e.key === ' ' && !playOn)) && !e.repeat) {
      e.preventDefault();
      press(e.shiftKey);
    }
  }
</script>

<div class="btn" data-root={c.id} style="left:{c.x - 16}px; top:{c.y - 20}px">
  <div class="led" class:on={lit} aria-hidden="true"></div>
  <div
    class="cap {c.cap}"
    class:disabled
    role="button"
    tabindex="0"
    aria-label={c.aria}
    aria-disabled={disabled ? 'true' : undefined}
    data-control={c.id}
    onpointerdown={(e) => { if (e.button === 0) { e.preventDefault(); (e.currentTarget as HTMLElement).focus(); press(e.shiftKey); } }}
    onkeydown={key}
    onpointerenter={(e) => tip.show(() => tooltip, e.clientX, e.clientY)}
    onpointerleave={() => tip.hide()}
  ></div>
  <div class="caption" class:disabled>{c.legend}</div>
</div>

<style>
  .btn { position: absolute; width: 32px; display: flex; flex-direction: column; align-items: center; }
  .led { width: 6px; height: 6px; border-radius: 50%; background: var(--led-off); margin-bottom: 3px; }
  .led.on { background: var(--led-on); box-shadow: 0 0 4px var(--led-on); }
  .cap { width: 24px; height: 34px; border-radius: 2px; cursor: pointer; box-shadow: inset 0 -3px 0 rgba(0,0,0,0.3); }
  .cap.white { background: var(--cap-white); } .cap.green { background: var(--cap-green); }
  .cap.blue { background: var(--cap-blue); } .cap.navy { background: var(--cap-navy); }
  .cap.red { background: var(--cap-red); } .cap.yellow { background: var(--cap-yellow); }
  .cap.orange { background: var(--cap-orange); } .cap.grey { background: var(--cap-grey); }
  .disabled { opacity: 0.4; }
  .cap.disabled { cursor: default; }
  .caption { margin-top: 2px; font-size: 9px; font-weight: 600; white-space: nowrap; }
</style>
