<script lang="ts">
  // The bank manager overlay (§5.5, F-13).
  import { host, send } from '../bridge';
  import { store } from '../store.svelte';

  let { onclose }: { onclose: () => void } = $props();
  const KEY_MODES = ['DUAL', 'SPLIT', 'WHOLE'];
  let editing = $state<number | null>(null);
  let draft = $state('');
  let notice = $state('');
  let noticeTimer: ReturnType<typeof setTimeout> | undefined;
  let dragFrom = $state<number | null>(null);
  let dragOver = $state<number | 'edit' | null>(null);
  const pendingReq = new Map<number, (n: number) => void>();

  const v = $derived(store.view);
  const panelUpper = $derived(v?.perf.panelMode === 1);
  const editHalf = $derived(v ? (panelUpper ? v.upper : v.lower) : null);
  const slotLabel = (s: number) => `${Math.floor(s / 8) + 1}${(s % 8) + 1}`;
  const marker = (s: number) => {
    if (!v) return '';
    const u = v.upper.slot === s ? 'U' : '';
    const l = v.perf.keyMode !== 2 && v.lower.slot === s ? 'L' : '';
    return u + l === 'UL' ? 'UL' : u + l;
  };
  const presetText = (p: number[]) =>
    v ? `${KEY_MODES[p[0]]} · L ${slotLabel(p[1] - 1)} ${v.names[p[1] - 1]} · U ${slotLabel(p[2] - 1)} ${v.names[p[2] - 1]}` : '';

  // File names longer than 40 characters are shortened in the middle (§5.5).
  export function shorten(name: string): string {
    const chars = [...name];
    if (chars.length <= 40) return name;
    return chars.slice(0, 20).join('') + '…' + chars.slice(chars.length - 19).join('');
  }
  export function showNotice(text: string) {
    notice = text;
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(() => (notice = ''), 4000);
  }

  host().onNotice((n) => {
    const cb = pendingReq.get(n.req);
    if (cb) {
      pendingReq.delete(n.req);
      cb(n.notice);
    }
  });
  function request(msg: Record<string, unknown>, done: (protectedNotice: boolean) => void) {
    const req = Math.floor(Math.random() * 1e9);
    pendingReq.set(req, (n) => done(n === 1));
    void send({ ...msg, req });
  }

  // Loads a file (Load file…, TAPE MEMORY LOAD, or a drop) and reports the result.
  export async function loadFile(file?: File) {
    let name: string | null;
    if (file) {
      name = file.name;
      await reportLoad(name, (h) => h.loadFile(file));
    } else {
      // the host reads the chosen file; the notice follows from its request
      name = await openAndLoad();
    }
  }
  async function reportLoad(name: string, run: (h: any) => Promise<{ status: string; req: number }>) {
    const h = host() as any;
    const waiting = new Promise<boolean>((resolve) => {});
    const r = await run(h);
    if (r.status === 'malformed') showNotice(`Not a VJP8 file: ${shorten(name)}`);
    else if (r.status === 'unreadable' || r.status === 'busy') showNotice(`Could not read ${shorten(name)}`);
    else {
      pendingReq.set(r.req, (n) => showNotice(n === 1 ? 'Memory is protected.' : `Loaded ${shorten(name)}`));
    }
    void waiting;
  }
  async function openAndLoad(): Promise<string | null> {
    const h = host() as any;
    if (typeof h.chooseFile === 'function') {
      const f: File | null = await h.chooseFile();
      if (!f) return null;  // Cancel changes nothing
      await reportLoad(f.name, (hh) => hh.loadFile(f));
      return f.name;
    }
    // desktop: the native side opens the dialog and reports through a notice
    const r = await h.openFile();
    if (r && typeof r === 'object') {
      const { name, status, req } = r as { name: string; status: string; req: number };
      if (status === 'malformed') showNotice(`Not a VJP8 file: ${shorten(name)}`);
      else if (status === 'unreadable') showNotice(`Could not read ${shorten(name)}`);
      else pendingReq.set(req, (n) => showNotice(n === 1 ? 'Memory is protected.' : `Loaded ${shorten(name)}`));
      return name;
    }
    return null;
  }

  export async function exportBank() {
    const r = (await send({ t: 'exportBank' })) as { name: string; text: string } | null;
    if (r) await doExport(r.name, r.text);
  }
  async function exportPatch() {
    const r = (await send({ t: 'exportPatch' })) as { name: string; text: string } | null;
    if (r) await doExport(r.name, r.text);
  }
  async function doExport(name: string, text: string) {
    const res: unknown = await host().saveExport(name, text);
    if (res === true) {
      showNotice(`Exported ${shorten(name)}`);
      void send({ t: 'exportDone' });
    } else if (typeof res === 'string' && res.startsWith('error:')) {
      showNotice(`Could not write ${res.slice(6)}`);
    }
  }

  function startRename(s: number) {
    editing = s;
    draft = v?.names[s] ?? '';
  }
  export function commitRename() {
    if (editing === null) return;
    const slot = editing;
    editing = null;
    if (draft === (v?.names[slot] ?? '')) return;
    request({ t: 'rename', slot, name: draft }, (prot) => {
      if (prot) showNotice('Memory is protected.');
    });
  }
  function renameKey(e: KeyboardEvent) {
    e.stopPropagation();
    if (e.key === 'Enter') commitRename();
    else if (e.key === 'Escape') editing = null;
  }

  // Rows are dragged by the slot cell (pointer drag).
  function dragStart(e: PointerEvent, s: number) {
    if (e.button !== 0) return;
    e.preventDefault();
    dragFrom = s;
  }
  function dragEnd() {
    if (dragFrom !== null && dragOver !== null) {
      const from = dragFrom;
      if (dragOver === 'edit') void send({ t: 'toEdit', slot: from });
      else if (dragOver !== from) {
        request({ t: 'copy', from, to: dragOver }, (prot) => {
          if (prot) showNotice('Memory is protected.');
        });
      }
    }
    dragFrom = null;
    dragOver = null;
  }
  function focusInput(node: HTMLInputElement) {
    node.focus();
    node.select();
  }
</script>

<svelte:window onpointerup={dragEnd} />

<div class="overlay" role="dialog" aria-label="Bank manager" aria-modal="true">
  <h2>BANK</h2>
  <div class="patches" role="list" aria-label="Patches">
    {#each v?.names ?? [] as name, s}
      <div class="row" role="listitem" class:over={dragOver === s} class:dragging={dragFrom === s}
        data-slot={s} onpointerenter={() => dragFrom !== null && (dragOver = s)}
        onpointerleave={() => dragOver === s && (dragOver = null)}>
        <button class="slot" data-slot-cell={s} aria-label="Slot {slotLabel(s)}"
          onpointerdown={(e) => dragStart(e, s)} ondblclick={() => send({ t: 'select', slot: s })}>{slotLabel(s)}</button>
        {#if editing === s}
          <input class="name-input" bind:value={draft} use:focusInput onkeydown={renameKey} onblur={commitRename}
            aria-label="Name of slot {slotLabel(s)}" />
        {:else}
          <button class="name" data-name-cell={s} aria-label="Name of slot {slotLabel(s)}: {name}"
            ondblclick={() => startRename(s)}>{name}</button>
        {/if}
        <span class="mark">{marker(s)}</span>
      </div>
    {/each}
  </div>
  <div class="side">
    <div class="presets" role="list" aria-label="Patch presets">
      {#each v?.presets ?? [] as p, i}
        <button class="preset" role="listitem" data-preset={i} ondblclick={() => send({ t: 'recall', p: i })}>
          <b>{'ABCDEFGH'[i]}</b> {presetText(p)}
        </button>
      {/each}
    </div>
    <div class="target" class:over={dragOver === 'edit'} data-edit-target role="region"
      aria-label="EDIT BUFFER ({panelUpper ? 'UPPER' : 'LOWER'})"
      onpointerenter={() => dragFrom !== null && (dragOver = 'edit')}
      onpointerleave={() => dragOver === 'edit' && (dragOver = null)}>
      <div>EDIT BUFFER ({panelUpper ? 'UPPER' : 'LOWER'})</div>
      <div class="target-name">{editHalf?.name ?? ''}</div>
    </div>
    <div class="buttons">
      <button onclick={() => loadFile()}>Load file…</button>
      <button onclick={exportBank}>Export bank</button>
      <button onclick={exportPatch}>Export patch</button>
      <label class="protect"><input type="checkbox" checked={v?.perf.memProtect === 1}
        onchange={(e) => send({ t: 'perf', id: 'memProtect', v: (e.currentTarget as HTMLInputElement).checked ? 1 : 0 })} />
        Memory protect</label>
      <button onclick={() => { commitRename(); onclose(); }}>Close</button>
    </div>
    <div class="notice" role="status" aria-live="polite">{notice}</div>
  </div>
</div>

<style>
  .overlay { position: absolute; width: 960px; height: 520px; background: var(--overlay); color: var(--legend);
    border: 1px solid var(--legend-dim); border-radius: 4px; box-sizing: border-box; padding: 14px 18px; display: grid;
    grid-template-columns: 420px 1fr; grid-template-rows: auto 1fr; gap: 10px 20px; font-size: 15px; }
  h2 { grid-column: 1 / 3; margin: 0; font-size: 18px; letter-spacing: 0.08em; }
  .patches { overflow-y: auto; border: 1px solid #3a3733; }
  .row { display: grid; grid-template-columns: 44px 1fr 30px; align-items: center; height: 26px; border-bottom: 1px solid #302d2a; }
  .row.over { background: #3a3530; }
  .row.dragging { opacity: 0.6; }
  .slot, .name, .preset { background: none; border: none; color: var(--legend); font: inherit; text-align: left; padding: 2px 6px; cursor: pointer; }
  .slot { font-variant-numeric: tabular-nums; cursor: grab; }
  .name-input { font: inherit; background: var(--tooltip); color: var(--legend); border: 1px solid var(--legend); }
  .mark { font-size: 12px; color: var(--legend); }
  .side { display: flex; flex-direction: column; gap: 10px; }
  .presets { display: flex; flex-direction: column; border: 1px solid #3a3733; }
  .preset { height: 24px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .target { border: 1px dashed var(--legend-dim); padding: 8px; min-height: 40px; }
  .target.over { background: #3a3530; }
  .target-name { font-size: 14px; color: var(--legend); }
  .buttons { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
  .buttons button { font: inherit; background: var(--header); color: var(--legend); border: 1px solid var(--legend-dim);
    padding: 4px 10px; cursor: pointer; }
  .protect { display: flex; gap: 4px; align-items: center; }
  .notice { min-height: 20px; color: var(--legend); }
</style>
