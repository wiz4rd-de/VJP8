<script lang="ts">
  // The MIDI window (SPEC §5.8): the active controller map with its assignments, the library of map
  // presets (R-M5) and the way into learn mode (R-U5).
  import { onDestroy } from 'svelte';
  import { host, send, type MidiFailure, type MidiPreset } from '../bridge';
  import { shorten } from '../files';
  import { SECTIONS } from '../layout';
  import { store } from '../store.svelte';
  import { controlKey, modesOf } from './controls';

  let { onclose, onlearn }: { onclose: () => void; onlearn: () => void } = $props();
  const lib = host().midiPresets;
  const MODES = { value: 'Value', step: 'Step', onoff: 'On/Off' };
  const same = (a: string, b: string) => a.toLowerCase() === b.toLowerCase();

  // ---------------------------------------------------------------- the active map and the library

  const active = $derived(store.view?.midiMap);
  let presets = $state.raw<MidiPreset[] | null>(null);  // null: not read yet
  let unread = $state('');                              // the place that could not be read, or ''
  let selected = $state(store.view?.midiMap.name ?? '');
  const chosen = $derived(presets?.find((p) => same(p.name, selected)));
  const own = $derived(presets?.find((p) => same(p.name, active?.name ?? '')));  // the preset the active map is named after
  const contents = $derived(JSON.stringify(active?.map));
  const equals = (p: MidiPreset) => JSON.stringify(p.map) === contents;
  const suffix = $derived(!presets ? '' : own ? (equals(own) ? '' : ' (edited)') : unread ? '' : ' (not saved)');
  const canSave = $derived(!!presets && !own?.factory && !(own && equals(own)));

  async function refresh() {
    const r = await lib.list();
    unread = r.failure?.detail ?? '';
    presets = r.presets;
    if (!chosen) selected = own?.name ?? presets[0]?.name ?? '';
  }
  void refresh();

  // One row per assigned control, in the panel's order.
  const rows = $derived(SECTIONS.flatMap((s) => s.controls).flatMap((c) => {
    const key = controlKey(c.id);
    const a = key ? active?.map[key] : undefined;
    return a ? [{ key, name: c.aria, cc: a.cc, mode: a.mode, modes: modesOf(c) }] : [];
  }));
  let clearedAt = -1;  // the row just cleared: the focus goes to the one that takes its place
  function clear(key: string, at: number) {
    clearedAt = at;
    void send({ t: 'midiClear', control: key });
  }

  // ---------------------------------------------------------------- notices and questions

  let notice = $state('');
  let noticeTimer: ReturnType<typeof setTimeout> | undefined;
  function showNotice(text: string) {
    notice = text;
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(() => (notice = ''), 4000);
  }
  function showFailure(f: MidiFailure, reading = false, name = '') {
    if (f.error === 'storage') showNotice(`Could not ${reading ? 'read' : 'write'} ${f.detail ?? 'the presets'}`);
    else if (f.error === 'missing') showNotice(`“${name}” is no longer there.`);
    else if (f.error === 'busy') showNotice('VSX-8 is busy. Try again.');
  }

  // A question, or a request for a name, in the window's bottom line. Everything else in the window waits
  // for it. The answer is the label of the button pressed or the name typed; null: cancelled.
  interface Prompt {
    text: string;
    answers: string[];
    field: boolean;
    done: (answer: string | null) => void;
  }
  let prompt = $state.raw<Prompt | null>(null);
  let draft = $state('');
  let closed = false;
  let returnTo: HTMLElement | null = null;
  function settle(answer: string | null) {
    const p = prompt;
    prompt = null;
    p?.done(answer);
  }
  function open(p: Omit<Prompt, 'done'>): Promise<string | null> {
    if (closed) return Promise.resolve(null);
    if (!prompt) returnTo = document.activeElement as HTMLElement | null;
    settle(null);
    notice = '';
    return new Promise((done) => (prompt = { ...p, done }));
  }
  const ask = (text: string, ...answers: string[]) => open({ text, answers, field: false });
  function askName(text: string, name: string, answer: string) {
    draft = name;
    return open({ text, answers: [answer], field: true });
  }
  const answer = (label: string) => settle(prompt?.field ? draft : label);
  onDestroy(() => {
    closed = true;
    clearTimeout(noticeTimer);
    settle(null);
  });
  // Esc cancels a question first (App.svelte); false: there was none, and the window closes.
  export function escape(): boolean {
    if (!prompt) return false;
    settle(null);
    return true;
  }
  function fieldKey(e: KeyboardEvent) {
    if (e.key === 'Escape' || e.key === 'Tab') return;  // the window's handler
    e.stopPropagation();
    if (e.key !== 'Enter') return;
    e.preventDefault();  // or it would press the button that gets the focus back
    if (!e.repeat && !e.isComposing) settle(draft);
  }
  // The second click of a double-click presses nothing: the first may have brought up a question, or moved
  // another row, under the pointer. A double-click on a preset is an event of its own.
  function oneClick(e: MouseEvent) {
    if (e.detail > 1 && (e.target as Element).closest('button')) e.stopPropagation();
  }
  function takeFocus(node: HTMLElement) {
    node.focus();
    if (node instanceof HTMLInputElement) node.select();
  }

  // The chosen preset is in sight, also in a long list.
  $effect(() => {
    if (chosen) root.querySelector('.chosen')?.scrollIntoView({ block: 'nearest' });
  });

  // The focus never gets lost when the element that had it goes away or is disabled (R-U3).
  let root: HTMLElement;
  $effect(() => {
    void [prompt, chosen, canSave, rows];
    const a = document.activeElement;
    if (!presets || prompt || (a && a !== document.body && !a.matches(':disabled'))) return;
    const clears = clearedAt < 0 ? [] : [...root.querySelectorAll<HTMLElement>('[data-clear]')];
    const next = [clears[Math.min(clearedAt, clears.length - 1)], returnTo, root.querySelector<HTMLElement>('.chosen .pick')]
      .find((el) => el?.isConnected && !el.matches(':disabled'));
    clearedAt = -1;
    next?.focus();
  });

  // ---------------------------------------------------------------- the buttons

  // Stores the active map as a preset; a name in use asks once.
  async function saveAs(name: string) {
    let r = await lib.save(name);
    if ('error' in r && r.error === 'exists' && (await ask(`Replace the preset “${r.name}” with the active map?`, 'Replace')))
      r = await lib.save(name, true);
    if ('error' in r && (r.error === 'name' || r.error === 'factory'))
      return newName(r.error === 'name' ? 'Enter a name:' : `“${r.name}” is a factory preset. Another name:`, '');
    if (!('error' in r)) {
      selected = r.name;
      showNotice(`Saved “${r.name}”`);
    } else showFailure(r);
    await refresh();
  }
  async function newName(text: string, name: string) {
    const typed = await askName(text, name, 'Save');
    if (typed !== null) await saveAs(typed);
  }
  async function load(name: string) {
    await refresh();  // another instance may have changed or deleted the preset that has these contents
    if (!presets?.some(equals) && !(await ask(`Load “${name}”? The active map has unsaved changes.`, 'Load'))) return;
    const r = await lib.load(name);
    if ('error' in r) showFailure(r, true, name);
    else showNotice(`Loaded “${r.name}”`);
    await refresh();
  }
  async function rename(from: string) {
    let text = `New name for “${from}”:`;
    let to: string | null = from;
    while ((to = await askName(text, to, 'Rename')) !== null) {
      const r = await lib.rename(from, to);
      if ('error' in r && ['exists', 'factory', 'name'].includes(r.error)) {
        text = r.error === 'name' ? 'Enter a name:' : `There is already a preset “${r.name}”. Another name:`;
        continue;
      }
      if ('error' in r) showFailure(r, false, from);
      else {
        selected = r.name;
        showNotice(`Renamed “${from}” to “${r.name}”`);
      }
      break;
    }
    await refresh();
  }
  async function remove(p: MidiPreset) {
    if (!(await ask(`Delete the preset “${p.name}”?${p === own ? ' The active map stays.' : ''}`, 'Delete'))) return;
    const r = await lib.delete(p.name);
    if ('error' in r) showFailure(r, false, p.name);
    else showNotice(`Deleted “${r.name}”`);
    await refresh();
  }
  // Import…, or a file dropped on the window (F-13). A name in use asks; the active map stays.
  export async function importMap(from?: File) {
    settle(null);
    const options: { as?: string; replace?: boolean } = {};
    let r = await lib.import(from);
    while (r && 'error' in r && r.source) {
      const { source } = r;
      if (r.error === 'exists') {
        const a: string | null = await ask(`There is already a preset “${r.name}”.`, 'Replace', 'Other name…');
        if (a === null) return void refresh();
        if (a === 'Replace') {
          r = await lib.import(source, { ...options, replace: true });
          continue;
        }
      } else if (r.error !== 'factory' && r.error !== 'name') break;
      const text = r.error === 'factory' ? `“${r.name}” is a factory preset. Another name:` : 'Import under the name:';
      const as: string | null = await askName(text, r.error === 'exists' ? (r.name ?? '') : '', 'Import');
      if (as === null) return void refresh();
      options.as = as;
      r = await lib.import(source, options);
    }
    if (!r) return;  // Cancel in the file dialog
    if (!('error' in r)) {
      selected = r.name;
      showNotice(`Imported “${r.name}”`);
    } else if (r.error === 'malformed') showNotice(`Not a VSX-8 MIDI map: ${shorten(r.file)}`);
    else if (r.error === 'unreadable') showNotice(`Could not read ${shorten(r.file)}`);
    else showFailure(r);
    await refresh();
  }
  // Without a name: the active map as it is, unsaved changes included.
  async function exportMap(name?: string) {
    const r = await lib.export(name);
    if (r && 'error' in r) showFailure(r, false, name);
    else if (r) showNotice(`Exported ${shorten(r.file)}`);
    await refresh();
  }
</script>

<!-- A held Enter presses nothing: it may have moved here from the button that opened the window or a question. -->
<div class="overlay" role="dialog" aria-label="MIDI" aria-modal="true" tabindex="-1" bind:this={root} onclickcapture={oneClick}
  onkeydown={(e) => { if (e.key === 'Enter' && e.repeat) e.preventDefault(); }}>
  <h2>MIDI</h2>
  <fieldset class="work" disabled={!!prompt} aria-label="Controller map">
    <div class="active">
      <span class="name" data-active-map>Active map: <b>{active?.name}</b>{suffix}</span>
      <button onclick={onlearn}>Learn</button>
      <button disabled={!canSave} onclick={() => saveAs(active?.name ?? '')}>Save</button>
      <button onclick={() => newName('Save the active map as:', own?.factory ? '' : (active?.name ?? ''))}>Save as…</button>
      <button aria-label="Export active map…" onclick={() => exportMap()}>Export…</button>
    </div>
    <div class="columns">
      <div class="column">
        <h3>PRESETS</h3>
        <div class="list" role="list" aria-label="Presets">
          {#each presets ?? [] as p (p.name)}
            <div class="row preset" class:chosen={p === chosen} role="listitem">
              <button class="pick" aria-pressed={p === chosen} onclick={() => (selected = p.name)} ondblclick={() => load(p.name)}>{p.name}</button>
              <span class="mark">{p.factory ? 'factory' : ''}</span>
              <span class="mark">{p === own ? 'active' : ''}</span>
            </div>
          {/each}
          {#if unread}<div class="note">Could not read {unread}</div>{/if}
        </div>
        <div class="buttons">
          <button disabled={!chosen} onclick={() => load(chosen!.name)}>Load</button>
          <button disabled={!chosen || chosen.factory} onclick={() => rename(chosen!.name)}>Rename</button>
          <button disabled={!chosen || chosen.factory} onclick={() => remove(chosen!)}>Delete</button>
          <button onclick={() => importMap()}>Import…</button>
          <button aria-label="Export preset…" disabled={!chosen} onclick={() => exportMap(chosen!.name)}>Export…</button>
        </div>
      </div>
      <div class="column">
        <h3>ASSIGNMENTS</h3>
        <div class="list" role="list" aria-label="Assignments">
          {#each rows as r, i (r.key)}
            <div class="row assignment" role="listitem" data-assignment={r.key}>
              <span class="name">{r.name}</span>
              <span>CC {r.cc}</span>
              {#if r.modes.length > 1}
                <select aria-label="Mode of {r.name}" value={r.mode}
                  onchange={(e) => send({ t: 'midiMode', control: r.key, mode: e.currentTarget.value })}>
                  {#each r.modes as m}<option value={m}>{MODES[m]}</option>{/each}
                </select>
              {:else}
                <span class="mode">{MODES[r.mode]}</span>
              {/if}
              <button data-clear aria-label="Clear {r.name}" onclick={() => clear(r.key, i)}>Clear</button>
            </div>
          {:else}
            <div class="note">No assignments. Press Learn to start.</div>
          {/each}
        </div>
      </div>
    </div>
  </fieldset>
  <div class="foot">
    {#key prompt}
      {#if prompt}
        <div class="prompt" role="group" aria-labelledby="midi-prompt">
          <span class="question" id="midi-prompt">{prompt.text}</span>
          {#if prompt.field}
            <input type="text" maxlength="24" aria-labelledby="midi-prompt" bind:value={draft} use:takeFocus onkeydown={fieldKey} />
          {/if}
          {#each prompt.answers as label}<button onclick={() => answer(label)}>{label}</button>{/each}
          {#if prompt.field}
            <button onclick={() => settle(null)}>Cancel</button>
          {:else}
            <button use:takeFocus onclick={() => settle(null)}>Cancel</button>
          {/if}
        </div>
      {/if}
    {/key}
    <div class="notice" role="status" aria-live="polite">{notice}</div>
    <button onclick={onclose}>Close</button>
  </div>
</div>

<style>
  .overlay { position: absolute; width: 960px; height: 520px; background: var(--overlay); color: var(--legend);
    border: 1px solid var(--legend-dim); border-radius: 4px; box-sizing: border-box; padding: 14px 18px; font-size: 15px;
    display: flex; flex-direction: column; gap: 10px; }
  h2 { margin: 0; font-size: 18px; letter-spacing: 0.08em; }
  h3 { margin: 0; font-size: 15px; letter-spacing: 0.04em; }
  .work { flex: 1; min-width: 0; min-height: 0; margin: 0; padding: 0; border: 0; }
  .work:disabled { opacity: 0.4; }
  .work:not(:disabled) button:disabled { opacity: 0.4; cursor: default; }
  .active { height: 30px; display: flex; gap: 8px; align-items: center; }
  .active .name { flex: 1; font-size: 17px; }
  .columns { height: 350px; margin-top: 10px; display: grid; grid-template-columns: 400px 1fr; gap: 20px; }
  .column { min-width: 0; min-height: 0; display: flex; flex-direction: column; gap: 6px; }
  .list { flex: 1; overflow-y: auto; border: 1px solid #3a3733; }
  .row { display: grid; gap: 8px; align-items: center; height: 28px; padding: 0 6px; border-bottom: 1px solid #302d2a; }
  .preset { grid-template-columns: 1fr 50px 44px; }
  .preset.chosen { background: #3a3530; }
  .assignment { grid-template-columns: 1fr 50px 90px 56px; }
  .name, .pick { min-width: 0; white-space: pre; overflow: hidden; text-overflow: ellipsis; }
  .mark { font-size: 13px; }
  .mode { padding-left: 5px; }
  .note { padding: 8px; overflow-wrap: anywhere; }
  button, input { font: inherit; background: var(--header); color: var(--legend); border: 1px solid var(--legend-dim); padding: 3px 10px; }
  button { cursor: pointer; white-space: nowrap; }
  .pick { align-self: stretch; background: none; border: none; text-align: left; padding: 0; }
  .assignment button { padding: 1px 8px; }
  .buttons { display: flex; gap: 8px; }
  .foot { height: 44px; display: flex; gap: 12px; align-items: center; }
  .prompt { flex: 1; min-width: 0; display: flex; gap: 8px; align-items: center; }
  .prompt input { width: 210px; user-select: text; -webkit-user-select: text; }
  .notice { flex: 1; min-width: 0; max-height: 44px; overflow: hidden; overflow-wrap: anywhere; }
  .prompt ~ .notice { display: none; }
  .question, .notice { white-space: pre-wrap; }  /* names may differ only in spaces */
  .question { min-width: 0; overflow-wrap: anywhere; }
</style>
