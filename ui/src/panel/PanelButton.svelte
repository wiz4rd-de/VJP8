<script lang="ts">
  // A colour-coded panel button with its LED (§5.2, §11).
  import { send } from '../bridge';
  import type { Control } from '../layout';
  import { BTN } from '../layout';
  import { controlKey } from '../midi/controls';
  import { learn } from '../midi/learn.svelte';
  import { store } from '../store.svelte';
  import { tip } from './controls.svelte';

  let { c, onaction }: { c: Control; onaction?: (id: string) => void } = $props();
  // In learn mode the buttons without a CC are the disabled ones (R-U5).
  const disabled = $derived(learn.active ? !controlKey(c.id) : c.btn === BTN.PANEL_LOWER && store.view?.perf.keyMode === 2);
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
  <div
    class="cap {c.cap}"
    class:disabled
    role="button"
    tabindex="0"
    aria-label={c.aria}
    aria-describedby={learn.badgeId(c.id)}
    aria-disabled={disabled ? 'true' : undefined}
    data-control={c.id}
    onpointerdown={(e) => { if (e.button === 0) { e.preventDefault(); (e.currentTarget as HTMLElement).focus(); press(e.shiftKey); } }}
    onkeydown={key}
    onpointerenter={(e) => tip.show(() => tooltip, e.clientX, e.clientY)}
    onpointerleave={() => tip.hide()}
  ><div class="led" class:on={lit} class:none={c.led === undefined || c.led < 0} aria-hidden="true"></div></div>
  <div class="caption" class:disabled>{c.legend}</div>
</div>

<style>
  /* The LED sits in the top of the cap, as on the hardware; the space above keeps §5.2's geometry. */
  .btn { position: absolute; width: 32px; padding-top: 9px; display: flex; flex-direction: column; align-items: center; }
  .cap { position: relative; width: 24px; height: 34px; border-radius: 2px; cursor: pointer;
    background-image: linear-gradient(to bottom, rgba(255,255,255,0.16), rgba(255,255,255,0) 45%, rgba(0,0,0,0.12));
    box-shadow: inset 0 -4px 0 rgba(0,0,0,0.28), 0 1px 0 #000, 0 0 0 1px rgba(0,0,0,0.6); }
  .led { position: absolute; left: 9px; top: 5px; width: 6px; height: 6px; border-radius: 50%; background: var(--led-off);
    box-shadow: inset 0 1px 1px rgba(0,0,0,0.5); }
  .led.on { background: var(--led-on); box-shadow: 0 0 4px var(--led-on); }
  .led.none { display: none; }
  .cap.white { background-color: var(--cap-white); } .cap.green { background-color: var(--cap-green); }
  .cap.teal { background-color: var(--cap-teal); } .cap.blue { background-color: var(--cap-blue); }
  .cap.red { background-color: var(--cap-red); } .cap.yellow { background-color: var(--cap-yellow); }
  .cap.orange { background-color: var(--cap-orange); }
  .disabled { opacity: 0.4; }
  .cap.disabled { cursor: default; }
  .caption { margin-top: 2px; font-size: 9px; font-weight: 600; white-space: nowrap; }
</style>
