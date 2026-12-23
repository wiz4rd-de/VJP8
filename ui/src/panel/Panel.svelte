<script lang="ts">
  // The front panel (§5.2): three rows of sections on a 1820 x 650 canvas, drawn after the original
  // panel (D-125): orange header bars with a guide line down to each control, thin rules between the
  // rows and section groups, a vent grille and the wordmark in the top strip, metal end cheeks.
  import { SECTIONS, LED, GEO } from '../layout';
  import { store } from '../store.svelte';
  import Display from './Display.svelte';
  import Knob from './Knob.svelte';
  import LearnLayer from './LearnLayer.svelte';
  import Lever from './Lever.svelte';
  import Pad from './Pad.svelte';
  import PanelButton from './PanelButton.svelte';
  import Rotary from './Rotary.svelte';
  import Slider from './Slider.svelte';
  import Switch from './Switch.svelte';
  import { learn, learnGuard } from '../midi/learn.svelte';
  import { tip } from './controls.svelte';

  let { onaction }: { onaction: (id: string) => void } = $props();

  // Guide lines: from under each row-1 header bar down to the top of the control's legend (above the
  // LFO RATE LEDs for that slider).
  const HEADER_BOTTOM = 50 + 4 + 20;
  const guides = SECTIONS.filter((s) => s.y === 50 && s.legend).flatMap((s) => s.controls.map((c) => {
    const n = c.lines ? c.lines.split('\n').length : 0;
    const top = c.id === 'lfoRate' ? c.y - 40 : c.y - GEO.legendGap - n * GEO.legendPx;
    return { id: c.id, x: c.x, y: HEADER_BOTTOM + 2, h: top - 3 - (HEADER_BOTTOM + 2) };
  }));
  // Rules between the row-1 groups (master | synth, VCO-2 | mixer, VCA | envelopes) and between the
  // row-2 groups, as on the hardware.
  const vRules1 = [214, 936, 1438];
  const vRules2 = [174, 666, 864, 1022, 1316, 1640];
  // ARPEGGIO's RANGE and MODE brackets under the buttons.
  const arp = SECTIONS.find((s) => s.id === 'arp')!.controls;
  const bracket = (from: string, to: string) => {
    const a = arp.find((c) => c.id === from)!.x, b = arp.find((c) => c.id === to)!.x;
    return { left: a - 12, width: b - a + 24 };
  };
  const arpBrackets = [{ label: 'RANGE', ...bracket('arpRange1', 'arpRange4') }, { label: 'MODE', ...bracket('arpMode0', 'arpMode3') }];
</script>

<div class="panel" class:learning={learn.active} {@attach learnGuard}>
  <div class="cheek left"></div>
  <div class="cheek right"></div>
  <div class="grille" aria-hidden="true"></div>
  <div class="wordmark" aria-hidden="true">VSX-8</div>
  <div class="plate" aria-hidden="true">VSX-8</div>
  {#each [44, 344, 444] as y}
    <div class="hrule" style="top:{y}px" aria-hidden="true"></div>
  {/each}
  {#each vRules1 as x}
    <div class="vrule" style="left:{x}px; top:54px; height:282px" aria-hidden="true"></div>
  {/each}
  {#each vRules2 as x}
    <div class="vrule" style="left:{x}px; top:354px; height:82px" aria-hidden="true"></div>
  {/each}
  {#each guides as g (g.id)}
    <div class="guide" style="left:{g.x}px; top:{g.y}px; height:{g.h}px" aria-hidden="true"></div>
  {/each}
  {#each SECTIONS as s (s.id)}
    <div class="box {s.id}" class:row1={s.y === 50} data-section={s.id} style="left:{s.x}px; top:{s.y}px; width:{s.w}px; height:{s.h}px">
      {#if s.y === 50 && s.legend}
        <div class="header">{s.legend}</div>
      {:else if s.legend}
        <div class="group" data-root="group-{s.id}"><span>{s.legend}</span></div>
      {/if}
      {#if s.id === 'arp'}
        {#each arpBrackets as b}
          <div class="bracket" data-root="group-arp" style="left:{b.left - s.x}px; width:{b.width}px"><span>{b.label}</span></div>
        {/each}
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
        <!-- In learn mode MIDI is lit and pressed, and the others are disabled (R-U5). A held Enter must not press MIDI again. -->
        <button class="text-button" class:lit={c.id === 'midi' && learn.active} class:disabled={c.id !== 'midi' && learn.active}
          data-root={c.id} style="left:{c.x - c.wide! / 2}px; top:{c.y}px; width:{c.wide}px" data-control={c.id} aria-label={c.aria}
          aria-pressed={c.id === 'midi' && learn.active ? 'true' : undefined}
          aria-disabled={c.id !== 'midi' && learn.active ? 'true' : undefined}
          onclick={() => onaction(c.id)} onkeydown={(e) => { if (e.repeat && e.key === 'Enter') e.preventDefault(); }}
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
  <LearnLayer />
</div>

<style>
  .panel { position: absolute; left: 0; top: 0; width: 1820px; height: 650px; background: var(--panel); overflow: hidden;
    background-image: linear-gradient(to bottom, rgba(255,255,255,0.03), rgba(255,255,255,0) 40%); }
  /* brushed-metal end cheeks */
  .cheek { position: absolute; top: 0; width: 20px; height: 650px; background: var(--cheek);
    background-image: linear-gradient(to right, rgba(0,0,0,0.35), rgba(255,255,255,0.25) 45%, rgba(0,0,0,0.2)); }
  .cheek.left { left: 0; } .cheek.right { right: 0; }
  /* the vent grille of the top strip, and the wordmark at its right where the hardware shows its model */
  .grille { position: absolute; left: 40px; top: 12px; width: 1480px; height: 24px; border-radius: 2px;
    background: repeating-linear-gradient(to right, #080808 0 3px, #2a2928 3px 7px); box-shadow: inset 0 1px 2px #000; }
  .wordmark { position: absolute; right: 40px; top: 1px; font-family: 'Oswald', sans-serif; font-weight: 500; font-size: 36px;
    line-height: 42px; letter-spacing: 0.08em; color: #D8D4CB; text-shadow: 0 1px 0 #000; }
  .plate { position: absolute; left: 34px; top: 56px; font-family: 'Oswald', sans-serif; font-weight: 500; font-size: 18px;
    line-height: 20px; letter-spacing: 0.08em; color: var(--legend); }
  .hrule { position: absolute; left: 20px; right: 20px; height: 1px; background: var(--rule); opacity: 0.55; }
  .vrule { position: absolute; width: 1px; background: var(--rule); opacity: 0.45; }
  .guide { position: absolute; width: 1px; margin-left: -0.5px; background: var(--legend-dim); opacity: 0.7; pointer-events: none; }
  .guide::after { content: ''; position: absolute; left: -2px; bottom: -3px; border: 2.5px solid transparent;
    border-top: 3px solid var(--legend-dim); border-bottom: 0; }
  .box { position: absolute; box-sizing: border-box; border: 1px solid transparent; }
  .box.perfBox { background: var(--perf); border-color: #3a3836; border-radius: 3px; box-shadow: inset 0 1px 3px #000; }
  /* orange header bars with dark legends */
  .header { margin: 4px 3px 0; height: 20px; background: var(--accent); color: var(--header-text); font-weight: 600; font-size: 13px;
    letter-spacing: 0.08em; text-align: center; line-height: 20px; border-radius: 1px;
    box-shadow: inset 0 -1px 0 rgba(0,0,0,0.25), inset 0 1px 0 rgba(255,255,255,0.18); }
  .group { position: absolute; top: 3px; left: 4px; right: 4px; display: flex; align-items: center; gap: 3px; white-space: nowrap;
    font-size: 11px; font-weight: 600; letter-spacing: 0.05em; color: var(--legend); }
  .group::before, .group::after, .bracket::before, .bracket::after { content: ''; flex: 1; height: 5px;
    border-top: 1px solid var(--legend-dim); }
  .group::before, .bracket::before { border-left: 1px solid var(--legend-dim); }
  .group::after, .bracket::after { border-right: 1px solid var(--legend-dim); }
  .bracket { position: absolute; bottom: 3px; display: flex; align-items: center; gap: 3px; font-size: 7px; font-weight: 600;
    letter-spacing: 0.05em; color: var(--legend-dim); line-height: 8px; }
  .bracket::before, .bracket::after { border-top: 0; border-bottom: 1px solid var(--legend-dim); height: 4px; margin-bottom: 4px; }
  .lfo-leds { position: absolute; display: flex; gap: 4px; font-size: 7px; transform: translateX(-50%); }
  .lfo-leds span, .text-led { display: flex; flex-direction: column; align-items: center; gap: 2px; }
  .lfo-leds i, .text-led i { width: 6px; height: 6px; border-radius: 50%; background: var(--led-off); display: block; }
  .lfo-leds i.on, .text-led i.on { background: var(--led-on); box-shadow: 0 0 4px var(--led-on); }
  /* wider than its text: the ends reach over the neighbouring button caps and must not take their clicks */
  .text-led { position: absolute; width: 60px; pointer-events: none; font-size: 9px; font-weight: 600; line-height: 9px; text-align: center; }
  .text-led span { white-space: pre; }
  .text-button { position: absolute; height: 30px; background: var(--header); color: var(--legend);
    border: 1px solid var(--legend-dim); border-radius: 3px; font-size: 14px; font-weight: 600; letter-spacing: 0.05em; cursor: pointer; }
  .text-button.lit { background: var(--accent); border-color: var(--accent); color: var(--header-text); }
  .text-button.disabled { opacity: 0.4; cursor: default; }
  .learning :global([data-control]:not([aria-disabled])) { cursor: pointer; }
  /* Delete clears the focused control, so a click shows the ring too. */
  .learning :global([data-control]:focus) { outline: 2px solid var(--legend); outline-offset: 1px; }
</style>
