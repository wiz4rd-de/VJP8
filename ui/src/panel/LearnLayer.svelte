<script lang="ts">
  // Learn mode's part of the panel (R-U5): a badge with the CC of each assignable control, and the status
  // line in the free area of row 3. The live region stays in the page, so that its changes are announced.
  import { SECTIONS, badgeTop } from '../layout';
  import { controlKey } from '../midi/controls';
  import { learn } from '../midi/learn.svelte';

  const targets = SECTIONS.flatMap((s) => s.controls).filter((c) => controlKey(c.id));
</script>

{#if learn.active}
  {#each targets as c (c.id)}
    <div class="badge" class:none={learn.ccOf(c.id) === undefined} class:armed={learn.armed === controlKey(c.id)}
      data-root={c.id} data-badge={c.id} style="left:{c.x - 10}px; top:{badgeTop(c)}px" id={learn.badgeId(c.id)} aria-label={learn.describe(c.id)} aria-hidden="true">{learn.ccOf(c.id) ?? '–'}</div>
  {/each}
{/if}
<div class="learn" class:on={learn.active}>
  {#if learn.active}<div class="title">MIDI LEARN</div>{/if}
  <div class="status" aria-live="polite" data-learn-status>{learn.status}</div>
  {#if learn.active}
    <div class="help">Click a control or press Enter on it, then move a control on your MIDI device. Delete clears its CC. Esc or MIDI ends learn mode.</div>
  {/if}
</div>

<style>
  .badge { position: absolute; width: 20px; height: 12px; box-sizing: border-box; border: 1px solid var(--legend-dim); border-radius: 2px;
    background: var(--tooltip); color: var(--legend); font-size: 10px; font-weight: 600; line-height: 10px; text-align: center;
    pointer-events: none; }
  .badge.none { color: var(--legend-dim); border-color: transparent; }
  /* The armed badge blinks like the panel's LEDs (§5.2): 400 ms on, 400 ms off, starting on. */
  .badge.armed { background: var(--accent); border-color: var(--header-text); color: var(--header-text); animation: blink 800ms step-end infinite; }
  @keyframes blink {
    50% { background: var(--tooltip); border-color: var(--legend-dim); color: var(--legend); }
  }
  .learn { position: absolute; left: 680px; top: 478px; width: 780px; pointer-events: none; }
  .learn.on { border-left: 3px solid var(--accent); padding: 2px 0 4px 16px; }
  .title { font-size: 13px; font-weight: 600; letter-spacing: 0.08em; line-height: 18px; }
  .status { font-size: 20px; font-weight: 600; line-height: 26px; }
  .help { font-size: 14px; line-height: 20px; margin-top: 4px; color: var(--legend-dim); }
</style>
