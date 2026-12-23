<script lang="ts">
  // The UI root: the scaled 1820 x 650 canvas (§5.1), the web page states (§5.7), the overlays,
  // the tooltip, the computer-keyboard map (§7.7) and the shortcuts (R-U2).
  import { onMount } from 'svelte';
  import BankManager from './bank/BankManager.svelte';
  import { host, send, setHost, type Host } from './bridge';
  import { KeyboardMap, type KbdAction } from './keyboard';
  import { BTN, CANVAS } from './layout';
  import { learn } from './midi/learn.svelte';
  import MidiWindow from './midi/MidiWindow.svelte';
  import Panel from './panel/Panel.svelte';
  import { textFocused, tip } from './panel/controls.svelte';
  import Settings from './settings/Settings.svelte';
  import { store } from './store.svelte';
  import { WebHost, type WebFailure } from './web/host.svelte';

  let { desktop }: { desktop: Host | null } = $props();
  let web: WebHost | null = null;
  let failure = $state<WebFailure>(null);
  let loading = $state(true);
  type Overlay = 'bank' | 'settings' | 'midi';
  let overlay = $state<Overlay | null>(null);
  let bank = $state<BankManager | null>(null);
  let midiWindow = $state<MidiWindow | null>(null);
  let vw = $state(window.innerWidth), vh = $state(window.innerHeight);
  let webState = $state<{ noAudio: boolean; saveFailed: boolean }>({ noAudio: false, saveFailed: false });
  let midiProxy = $state<{ available: boolean; inputs: { id: string; name: string; enabled: boolean }[] } | null>(null);
  // What to do once the bank manager or the MIDI window is there (a drop, TAPE SAVE/LOAD). Reactive, so the
  // effect below also runs when it is already open (the overlay itself does not change then).
  let afterOpen = $state.raw<(() => void) | null>(null);

  // Scale (§5.1, §4.5 Zoom): uniform fit, clamped to 50-200 %; on the web a zoom percentage caps it.
  const zoom = $derived(store.view?.settings.zoom ?? 0);
  const fit = $derived(Math.min(vw / CANVAS.w, vh / CANVAS.h));
  const scale = $derived(Math.max(0.5, Math.min(desktop ? 2 : zoom ? zoom / 100 : 2, fit)));
  const offX = $derived(Math.max(0, (vw - CANVAS.w * scale) / 2));
  const offY = $derived(Math.max(0, (vh - CANVAS.h * scale) / 2));
  $effect(() => {
    document.body.classList.toggle('scroll', fit < 0.5);
  });

  // Play follows the core's keyboard-play setting (on in the web and standalone builds, off in the
  // plugin, R-K2); until the first view arrives the map plays nothing.
  const kbd = new KeyboardMap(onKbd, false);
  function onKbd(a: KbdAction) {
    switch (a.t) {
      case 'note': void send({ t: 'note', n: a.n, v: a.v, on: a.on }); break;
      case 'pedal': void send({ t: 'pedal', on: a.on }); break;
      case 'lever': void send({ t: 'lever', v: a.v, drag: false, panel: false }); break;
      case 'pad': void send({ t: 'pad', src: 2, on: a.on }); break;
      case 'play': void send({ t: 'setting', id: 'keyboardPlay', v: a.on ? 1 : 0 }); break;
    }
  }
  $effect(() => {
    const play = store.view?.settings.keyboardPlay;
    if (play !== undefined && (play === 1) !== kbd.play) kbd.setPlay(play === 1);
  });

  // An overlay is modal (R-U3): focus moves into it when it opens, Tab and Shift+Tab cycle through its
  // controls in reading order, and focus returns to where it was when it closes.
  let overlayEl = $state<HTMLElement | null>(null);
  let opener: HTMLElement | null = null;
  function tabbables(root: HTMLElement): HTMLElement[] {
    return [...root.querySelectorAll<HTMLElement>('button, input, select, textarea, a[href], [tabindex]')].filter(
      (el) => el.tabIndex >= 0 && !el.matches(':disabled') && el.getClientRects().length > 0,
    );
  }
  function cycleFocus(step: 1 | -1) {
    if (!overlayEl) return;
    const els = tabbables(overlayEl);
    if (!els.length) return;
    const i = els.indexOf(document.activeElement as HTMLElement);
    const next = i < 0 ? (step > 0 ? 0 : els.length - 1) : (i + step + els.length) % els.length;
    els[next].focus();
  }
  $effect(() => {
    if (overlay && overlayEl && !overlayEl.contains(document.activeElement)) tabbables(overlayEl)[0]?.focus();
  });

  function openOverlay(o: Overlay, then?: () => void) {
    learn.leave();
    // The MIDI window always returns the focus to its button: learn mode and a drop open it too (§5.8).
    if (o === 'midi') opener = document.querySelector<HTMLElement>('[data-control="midi"]');
    else if (!overlay) opener = document.activeElement instanceof HTMLElement ? document.activeElement : null;
    if (overlay === 'bank' && o !== 'bank') bank?.commitRename();
    overlay = o;
    tip.hide();
    afterOpen = then ?? null;
  }
  $effect(() => {
    if (afterOpen && ((overlay === 'bank' && bank) || (overlay === 'midi' && midiWindow))) {
      const f = afterOpen;
      afterOpen = null;
      f();
    }
  });
  function closeOverlay() {
    if (overlay === 'bank') bank?.commitRename();
    overlay = null;
    if (opener && opener.isConnected && opener !== document.body) opener.focus();
    else (document.activeElement as HTMLElement | null)?.blur?.();
    opener = null;
  }

  function startLearn() {
    closeOverlay();
    learn.enter();
  }

  // Panel actions outside the core: the overlays. In learn mode the MIDI button goes back to its window (R-U5).
  function onAction(id: string) {
    if (id === 'bank') openOverlay('bank');
    else if (id === 'settings') openOverlay('settings');
    else if (id === 'midi') openOverlay('midi');
    else if (id === 'tapeSave') openOverlay('bank', () => void bank?.exportBank());
    else if (id === 'tapeVerify') openOverlay('bank');
    else if (id === 'tapeLoad') openOverlay('bank', () => void bank?.loadFile());
  }

  // R-U2 shortcuts (Alt = Option on macOS), matched by position; they never play notes.
  function shortcut(code: string): (() => void) | null {
    if (code === 'KeyB') return () => openOverlay('bank');
    if (code === 'Comma') return () => openOverlay('settings');
    if (code === 'KeyM') return () => void send({ t: 'btn', b: BTN.MANUAL, shift: false });
    if (code === 'KeyW') return () => void send({ t: 'btn', b: BTN.WRITE, shift: false });
    if (/^Digit[1-8]$/.test(code)) return () => void send({ t: 'btn', b: BTN.PATCH1 + Number(code[5]) - 1, shift: false });
    return null;
  }

  function keydown(e: KeyboardEvent) {
    if (!store.started) return;
    if (e.key === 'Escape' && overlay) {
      // a held Esc does one thing; in the MIDI window it cancels a question first (§5.8)
      if (!e.repeat && !(overlay === 'midi' && midiWindow?.escape())) closeOverlay();
      e.preventDefault();
      return;
    }
    if (e.key === 'Escape' && learn.active) {
      if (!e.repeat) {
        learn.escape();
        if (!learn.active) openOverlay('midi');
      }
      e.preventDefault();
      return;
    }
    if (e.key === 'Tab' && overlay && !e.ctrlKey && !e.metaKey) {
      cycleFocus(e.shiftKey ? -1 : 1);  // focus stays in the overlay
      e.preventDefault();
      return;
    }
    if (e.altKey && !e.ctrlKey && !e.metaKey) {
      const act = shortcut(e.code);
      if (act) {
        e.preventDefault();
        if (!e.repeat && !learn.active) act();  // auto-repeat does not act again; learn mode has no shortcuts (R-U5)
        return;
      }
    }
    // Enter activates a focused checkbox: while play is on, Space is the hold pedal (R-K2).
    const a = document.activeElement;
    if (e.key === 'Enter' && a instanceof HTMLInputElement && a.type === 'checkbox') {
      e.preventDefault();
      if (!e.repeat) a.click();
      return;
    }
    if (overlay && textFocused()) return;
    if (kbd.keyDown(e, textFocused())) e.preventDefault();
  }
  function keyup(e: KeyboardEvent) {
    if (!store.started) return;
    if (kbd.keyUp(e, textFocused())) e.preventDefault();
  }
  function blur() {
    kbd.releaseAll();
  }
  function focusin() {
    if (textFocused()) kbd.releaseAll();  // a text field gaining focus releases all keys
  }

  // A file dropped anywhere on the window: only the first file; the bank manager, or for a controller map
  // the MIDI window, shows the result (F-13).
  function dragover(e: DragEvent) {
    if (e.dataTransfer?.types.includes('Files')) e.preventDefault();
  }
  // Behind the start card a drop is taken (so the browser does not open the file) and ignored.
  function drop(e: DragEvent) {
    const f = e.dataTransfer?.files?.[0];
    if (!f) return;
    e.preventDefault();
    if (!store.started) return;
    if (/\.vsx8midi$/i.test(f.name)) openOverlay('midi', () => void midiWindow?.importMap(f));
    else openOverlay('bank', () => void bank?.loadFile(f));
  }

  onMount(async () => {
    addEventListener('resize', () => {
      vw = window.innerWidth;
      vh = window.innerHeight;
    });
    if (desktop) {
      setHost(desktop);
      store.started = true;
      store.panelLit = true;
      loading = false;
      return;
    }
    web = new WebHost();
    setHost(web);
    failure = await web.load();  // the saved state is loaded before the card shows (F-1 step 3)
    loading = false;
    if (failure) return;
    awaitGesture(async () => {
      await web!.start();
      store.panelLit = true;
      webState = { noAudio: web!.noAudio, saveFailed: web!.saveFailed };
      setInterval(() => {
        webState = { noAudio: web!.noAudio, saveFailed: web!.saveFailed };
        midiProxy = { available: web!.midiAvailable, inputs: web!.midiInputs };
      }, 250);
    });
  });

  // Before the first gesture (§5.7): the panel with the display blank and all LEDs off, and the card.
  // The click or key that dismisses the card is swallowed whole: every pointer, mouse and click
  // event up to the click, or every key event up to the key's release, so nothing is activated.
  // Until the gesture, wheel events are swallowed too, so no control moves behind the card.
  const POINTER_EVENTS = ['pointerdown', 'mousedown', 'pointerup', 'mouseup', 'click', 'dblclick', 'auxclick', 'contextmenu'];
  const KEY_EVENTS = ['keydown', 'keypress', 'keyup'];
  function awaitGesture(onStart: () => void) {
    let gesture: 'pointer' | 'key' | null = null;
    let keyCode = '';
    let endTimer: ReturnType<typeof setTimeout> | undefined;
    const all = [...POINTER_EVENTS, ...KEY_EVENTS];
    const wheel = (e: Event) => {
      e.preventDefault();
      e.stopImmediatePropagation();
    };
    addEventListener('wheel', wheel, { capture: true, passive: false });
    const end = () => {
      clearTimeout(endTimer);
      for (const t of all) removeEventListener(t, guard, true);
      removeEventListener('blur', end);
    };
    function guard(e: Event) {
      const isKey = KEY_EVENTS.includes(e.type);
      if (gesture === null) {
        if (e.type !== 'pointerdown' && e.type !== 'keydown') {
          e.preventDefault();
          e.stopImmediatePropagation();
          return;
        }
        gesture = isKey ? 'key' : 'pointer';
        keyCode = isKey ? (e as KeyboardEvent).code : '';
        store.started = true;
        removeEventListener('wheel', wheel, { capture: true });
        addEventListener('blur', end);  // a key released outside the window never reports its keyup
        onStart();  // synchronously inside the gesture: the audio context resumes here
      } else if ((gesture === 'key') !== isKey) {
        return;  // another kind of input: the gesture is not swallowing it
      }
      e.preventDefault();
      e.stopImmediatePropagation();
      if (gesture === 'pointer' && e.type === 'click') end();
      else if (gesture === 'pointer' && e.type === 'pointerup') endTimer = setTimeout(end, 500);  // no click follows
      else if (gesture === 'key' && e.type === 'keyup' && (e as KeyboardEvent).code === keyCode) end();
    }
    for (const t of all) addEventListener(t, guard, true);
  }

  const failureText: Record<string, string> = {
    isolation: 'VSX-8 needs to be opened from http://localhost:5173 (cross-origin isolation is off).',
    worklet: 'VSX-8 needs a browser with AudioWorklet support (current Chrome, Edge or Safari 17+).',
    wasm: 'VSX-8 could not load its engine (vsx8.wasm). Build it with web/build.sh and reload the page.',
  };
</script>

<svelte:window onkeydown={keydown} onkeyup={keyup} onblur={blur} onfocusin={focusin} ondragover={dragover} ondrop={drop} onpagehide={() => learn.leave()} />

{#if failure}
  <div class="failure" role="alert">{failureText[failure]}</div>
{:else if !loading && (!desktop || store.view)}
  <div class="stage" style="width:{Math.max(vw, CANVAS.w * scale)}px; height:{Math.max(vh, CANVAS.h * scale)}px">
    <div class="canvas" style="transform: translate({offX}px, {offY}px) scale({scale})">
      <Panel onaction={onAction} />
    </div>
    {#if overlay}
      <!-- The scrim covers the whole stage, the bands around the canvas included: a click anywhere
           outside the overlay closes it (§5.5). The overlay sits on the canvas's coordinates. -->
      <!-- svelte-ignore a11y_click_events_have_key_events -->
      <!-- svelte-ignore a11y_no_static_element_interactions -->
      <div class="scrim" onmousedown={(e) => {
        if (overlayEl?.contains(e.target as Node)) return;
        e.preventDefault();  // the click would take the focus that closing gives back
        closeOverlay();
      }}>
        <div class="canvas" style="transform: translate({offX}px, {offY}px) scale({scale})">
          <div class="overlay-pos" bind:this={overlayEl}>
            {#if overlay === 'bank'}
              <BankManager bind:this={bank} onclose={closeOverlay} />
            {:else if overlay === 'midi'}
              <MidiWindow bind:this={midiWindow} onclose={closeOverlay} onlearn={startLearn} />
            {:else}
              <Settings onclose={closeOverlay}
                midi={midiProxy ? { ...midiProxy, set: (id, on) => web?.setMidiInput(id, on) } : null} />
            {/if}
          </div>
        </div>
      </div>
    {/if}
  </div>
  {#if !store.started && !desktop}
    <div class="card" role="dialog" aria-label="Start">Click or press any key to start VSX-8</div>
  {/if}
  {#if webState.noAudio}
    <div class="banner" role="status">No audio output available.</div>
  {/if}
  {#if webState.saveFailed}
    <div class="banner second" role="status">Changes will not be saved in this browser.</div>
  {/if}
  {#if tip.text && !overlay}
    <div class="tooltip" role="tooltip" style="left:{tip.x + 14}px; top:{tip.y + 16}px">{tip.text}</div>
  {/if}
{/if}

<style>
  .stage { position: relative; overflow: hidden; }
  .canvas { position: absolute; left: 0; top: 0; width: 1820px; height: 650px; transform-origin: 0 0; }
  .scrim { position: absolute; inset: 0; background: rgba(10, 9, 8, 0.55); }
  .overlay-pos { position: absolute; left: 430px; top: 65px; width: 960px; height: 520px; }
  .card { position: fixed; left: 50%; top: 50%; transform: translate(-50%, -50%); background: var(--overlay);
    color: var(--legend); border: 1px solid var(--legend-dim); padding: 22px 34px; font-size: 22px; border-radius: 6px; }
  .failure { position: fixed; left: 50%; top: 50%; transform: translate(-50%, -50%); max-width: 640px; text-align: center;
    color: var(--legend); font-size: 20px; line-height: 1.4; }
  .banner { position: fixed; left: 50%; top: 8px; transform: translateX(-50%); background: var(--overlay); color: var(--legend);
    border: 1px solid var(--legend-dim); padding: 4px 14px; font-size: 15px; border-radius: 3px; }
  .banner.second { top: 40px; }
  .tooltip { position: fixed; background: var(--tooltip); color: var(--legend); padding: 3px 8px; font-size: 14px;
    border: 1px solid #444; border-radius: 2px; pointer-events: none; white-space: nowrap; z-index: 10; }
</style>
