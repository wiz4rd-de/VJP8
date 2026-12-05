<script lang="ts">
  // The Settings overlay (§5.6): the §4.5 settings, split point, MIDI channel, omni, memory protect
  // and the device section. Changes apply immediately.
  import { host, send } from '../bridge';
  import { noteName } from '../layout';
  import { store } from '../store.svelte';

  let { onclose, midi }: {
    onclose: () => void;
    midi: { available: boolean; inputs: { id: string; name: string; enabled: boolean }[]; set: (id: string, on: boolean) => void } | null;
  } = $props();
  const v = $derived(store.view);
  const setting = (id: string, val: number) => send({ t: 'setting', id, v: val });
  const perf = (id: string, val: number) => send({ t: 'perf', id, v: val, panel: false });
  // The split-point field (§5.6, F-9) follows the view while nothing typed is pending. Enter or leaving
  // the field commits a typed value (clamped to 37-96) and shows the value sent: the view arrives
  // later, so reading it here would show (and on the next blur commit) the old split point.
  // Non-numbers and Esc revert (R-U1); Esc then closes Settings (R-U2).
  let split = $state('');
  let typed = false;  // not reactive: the effect below must not run again when it is cleared
  $effect(() => {
    if (v && !typed) split = String(v.perf.splitPoint);
  });
  function revertSplit() {
    typed = false;
    split = String(v?.perf.splitPoint ?? 60);
  }
  function commitSplit() {
    if (!typed) return;
    const n = Math.round(Number(split));
    if (!Number.isFinite(n) || split.trim() === '') return revertSplit();
    const val = Math.max(37, Math.min(96, n));
    typed = false;
    split = String(val);
    perf('splitPoint', val);
  }
  function splitKey(e: KeyboardEvent) {
    if (e.key === 'Escape') {
      revertSplit();  // the window's handler then closes the overlay
      return;
    }
    e.stopPropagation();
    if (e.key === 'Enter') commitSplit();
  }
  // Long MIDI device names: one line, shortened in the middle, full name in a tooltip (§8).
  const shortName = (s: string) => ([...s].length > 32 ? [...s].slice(0, 15).join('') + '…' + [...s].slice(-15).join('') : s);
  const status = $derived(host().statusLine());
</script>

<div class="overlay" role="dialog" aria-label="Settings" aria-modal="true">
  <h2>SETTINGS</h2>
  {#if v}
    <div class="grid">
      <label for="kcv">Key CV resolution</label>
      <select id="kcv" value={v.settings.kcvBits} onchange={(e) => setting('kcvBits', +e.currentTarget.value)}>
        <option value={14}>14-bit</option><option value={12}>12-bit</option>
      </select>
      <label for="variation">Voice variation</label>
      <select id="variation" value={v.settings.variation} onchange={(e) => setting('variation', +e.currentTarget.value)}>
        {#each [0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100] as p}<option value={p}>{p} %</option>{/each}
      </select>
      <label for="routing">Output routing</label>
      <select id="routing" value={v.settings.routing} onchange={(e) => setting('routing', +e.currentTarget.value)}>
        <option value={0}>MIX</option><option value={1}>SPLIT (Lower left, Upper right)</option>
      </select>
      <label for="velocity">Velocity → VCA</label>
      <input id="velocity" type="checkbox" checked={v.settings.velocity === 1}
        onchange={(e) => setting('velocity', e.currentTarget.checked ? 1 : 0)} />
      <label for="clockdiv">External clock division</label>
      <select id="clockdiv" value={v.settings.extClockDiv} onchange={(e) => setting('extClockDiv', +e.currentTarget.value)}>
        <option value={12}>8th (12 clocks)</option><option value={8}>8th triplet (8)</option><option value={6}>16th (6)</option>
      </select>
      <label for="oversample">Oversampling</label>
      <select id="oversample" value={v.settings.oversample} onchange={(e) => setting('oversample', +e.currentTarget.value)}>
        <option value={2}>2×</option><option value={4}>4×</option>
      </select>
      <label for="kbd">Computer keyboard play</label>
      <input id="kbd" type="checkbox" checked={v.settings.keyboardPlay === 1}
        onchange={(e) => setting('keyboardPlay', e.currentTarget.checked ? 1 : 0)} />
      <label for="zoom">Zoom</label>
      <select id="zoom" value={v.settings.zoom} onchange={(e) => setting('zoom', +e.currentTarget.value)}>
        <option value={0}>Fit</option>
        {#each [50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190, 200] as z}<option value={z}>{z} %</option>{/each}
      </select>
      <label for="split">Split point</label>
      <div class="split">
        <input id="split" type="text" inputmode="numeric" bind:value={split} onblur={commitSplit}
          oninput={() => (typed = true)} onkeydown={splitKey} />
        <span>{noteName(v.perf.splitPoint)} ({v.perf.splitPoint})</span>
      </div>
      <label for="channel">MIDI receive channel</label>
      <select id="channel" value={v.perf.midiChannel} onchange={(e) => perf('midiChannel', +e.currentTarget.value)}>
        {#each Array.from({ length: 16 }, (_, i) => i + 1) as ch}<option value={ch}>{ch}</option>{/each}
      </select>
      <label for="omni">Omni</label>
      <input id="omni" type="checkbox" checked={v.perf.omni === 1} onchange={(e) => perf('omni', e.currentTarget.checked ? 1 : 0)} />
      <label for="protect">Memory protect</label>
      <input id="protect" type="checkbox" checked={v.perf.memProtect === 1}
        onchange={(e) => perf('memProtect', e.currentTarget.checked ? 1 : 0)} />
    </div>
    {#if host().platform === 'web' || host().standalone}<div class="devices">
      <h3>Devices</h3>
      {#if host().platform === 'desktop'}
        <button onclick={() => host().openDevices()}>Audio/MIDI devices…</button>
      {:else if !midi || !midi.available}
        <p>MIDI not available — use the computer keyboard.</p>
      {:else}
        {#each midi.inputs as input (input.id)}
          <label class="device" title={input.name}>
            <input type="checkbox" checked={input.enabled} onchange={(e) => midi.set(input.id, e.currentTarget.checked)} />
            {shortName(input.name)}
          </label>
        {:else}
          <p>No MIDI inputs.</p>
        {/each}
      {/if}
    </div>{/if}
    <div class="status" role="status">{status}</div>
  {/if}
  <button class="close" onclick={onclose}>Close</button>
</div>

<style>
  .overlay { position: absolute; width: 960px; height: 520px; background: var(--overlay); color: var(--legend);
    border: 1px solid var(--legend-dim); border-radius: 4px; box-sizing: border-box; padding: 14px 18px; font-size: 15px;
    display: grid; grid-template-columns: 520px 1fr; grid-template-rows: auto 1fr auto; gap: 8px 30px; }
  h2 { grid-column: 1 / 3; margin: 0; font-size: 18px; letter-spacing: 0.08em; }
  h3 { margin: 0 0 6px; font-size: 15px; }
  .grid { display: grid; grid-template-columns: 220px 1fr; gap: 6px 12px; align-items: center; align-content: start; }
  select, input[type='text'] { font: inherit; background: var(--header); color: var(--legend); border: 1px solid var(--legend-dim); }
  /* Drawn by the page on every engine: WebKitGTK ignores a native select's background but keeps its
     colour (light text on a light box); the list itself is dark (color-scheme, option colours). */
  select { appearance: none; -webkit-appearance: none; color-scheme: dark; border-radius: 0; padding: 1px 24px 1px 4px;
    /* the arrow: two gradient half-triangles (no image URIs in the bundle, AC-SC3) */
    background-color: var(--header); background-repeat: no-repeat; background-size: 5px 5px;
    background-image: linear-gradient(45deg, transparent 50%, var(--legend) 50%),
      linear-gradient(-45deg, transparent 50%, var(--legend) 50%);
    background-position: right 12px center, right 7px center; }
  option { background: var(--header); color: var(--legend); }
  .split { display: flex; gap: 10px; align-items: center; }
  .split input { width: 60px; }
  .devices { align-self: start; }
  .device { display: block; white-space: nowrap; overflow: hidden; }
  .status { grid-column: 1 / 2; min-height: 20px; }
  .close { justify-self: end; font: inherit; background: var(--header); color: var(--legend); border: 1px solid var(--legend-dim);
    padding: 4px 14px; cursor: pointer; }
  button { font: inherit; background: var(--header); color: var(--legend); border: 1px solid var(--legend-dim); padding: 4px 10px; cursor: pointer; }
</style>
