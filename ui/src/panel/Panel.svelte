<script lang="ts">
  // The front panel (§5.2): three rows of section boxes on a 1820 x 650 canvas.
  import { SECTIONS, LED } from '../layout';
  import { store } from '../store.svelte';
  import Display from './Display.svelte';
  import Knob from './Knob.svelte';
  import Lever from './Lever.svelte';
  import Pad from './Pad.svelte';
  import PanelButton from './PanelButton.svelte';
  import Rotary from './Rotary.svelte';
  import Slider from './Slider.svelte';
  import Switch from './Switch.svelte';
  import { tip } from './controls.svelte';

  let { onaction }: { onaction: (id: string) => void } = $props();
</script>

<div class="panel">
  <div class="cheek left"></div>
  <div class="cheek right"></div>
  {#each SECTIONS as s (s.id)}
    <div class="box" class:row1={s.y === 50} data-section={s.id} style="left:{s.x}px; top:{s.y}px; width:{s.w}px; height:{s.h}px">
      {#if s.y === 50}
        <div class="header">{s.legend}</div>
      {:else if s.legend}
        <div class="group" data-root="group-{s.id}">{s.legend}</div>
      {/if}
    </div>
  {/each}
  {#each SECTIONS as s (s.id)}
    {#each s.controls as c (c.id)}
      {#if c.id === 'lfoRate'}
        <div class="lfo-leds" data-root="lfoRate" style="left:{c.x}px; top:{c.y - 40}px" aria-hidden="true">
          <span><i class:on={store.led(LED.LFO_LOWER)}></i>LOWER</span>
          <span><i class:on={store.led(LED.LFO_UPPER)}></i>UPPER</span>
        </div>
      {/if}
      {#if c.kind === 'slider'}
        <Slider {c} />
      {:else if c.kind === 'knob'}
        <Knob {c} />
      {:else if c.kind === 'switch'}
        <Switch {c} />
      {:else if c.kind === 'rotary'}
        <Rotary {c} />
      {:else if c.kind === 'button' && c.btn !== undefined}
        <PanelButton {c} {onaction} />
      {:else if c.kind === 'button'}
        <button class="text-button" data-root={c.id} style="left:{c.x - 45}px; top:{c.y}px" data-control={c.id} aria-label={c.aria}
          onclick={() => onaction(c.id)}
          onpointerenter={(e) => tip.show(c.legend, e.clientX, e.clientY)} onpointerleave={() => tip.hide()}>{c.legend}</button>
      {:else if c.kind === 'display'}
        <Display {c} />
      {:else if c.kind === 'lever'}
        <Lever {c} />
      {:else if c.kind === 'pad'}
        <Pad {c} />
      {:else if c.kind === 'text'}
        <div class="text-led" data-root={c.id} style="left:{c.x - 30}px; top:{c.y - 14}px" aria-hidden="true">
          <i class:on={c.led !== undefined && store.led(c.led)}></i>
          <span>{c.lines}</span>
        </div>
      {/if}
    {/each}
  {/each}
  <div class="wordmark" style="left:1676px; top:566px">VJP8</div>
</div>

<style>
  .panel { position: absolute; left: 0; top: 0; width: 1820px; height: 650px; background: var(--panel); overflow: hidden; }
  .cheek { position: absolute; top: 0; width: 20px; height: 650px; background: var(--cheek); }
  .cheek.left { left: 0; } .cheek.right { right: 0; }
  .box { position: absolute; box-sizing: border-box; border: 1px solid #1d1b1a; border-radius: 2px; }
  .header { height: 20px; background: var(--header); color: var(--legend); font-weight: 600; font-size: 13px;
    letter-spacing: 0.06em; text-align: center; line-height: 20px; border-bottom: 2px solid var(--accent); }
  .group { position: absolute; top: 3px; left: 0; right: 0; text-align: center; font-size: 11px; font-weight: 600;
    letter-spacing: 0.05em; color: var(--legend); }
  .lfo-leds { position: absolute; display: flex; gap: 4px; font-size: 7px; transform: translateX(-50%); }
  .lfo-leds span, .text-led { display: flex; flex-direction: column; align-items: center; gap: 2px; }
  .lfo-leds i, .text-led i { width: 6px; height: 6px; border-radius: 50%; background: var(--led-off); display: block; }
  .lfo-leds i.on, .text-led i.on { background: var(--led-on); box-shadow: 0 0 4px var(--led-on); }
  .text-led { position: absolute; width: 60px; font-size: 9px; font-weight: 600; line-height: 9px; text-align: center; }
  .text-led span { white-space: pre; }
  .text-button { position: absolute; width: 90px; height: 30px; background: var(--header); color: var(--legend);
    border: 1px solid var(--legend-dim); border-radius: 3px; font-size: 14px; font-weight: 600; letter-spacing: 0.05em; cursor: pointer; }
  .wordmark { position: absolute; font-family: 'Oswald', sans-serif; font-weight: 500; font-size: 40px; letter-spacing: 0.06em;
    color: var(--legend); }
</style>
