<script lang="ts">
  // Registration bar (§5.3): ◀ ▶, slot number and name with the EDITED dot, STORE, MANAGER, SETTINGS, and the
  // right-aligned notice area. While the manager is open, notices show inside it instead.
  import { BOXES } from '../layout';
  import { useApp } from '../ctx';

  const { store, ui, actions } = useApp();
  const box = $derived(store.mode === 'dual' ? BOXES.barDual : BOXES.barSingle);
  const message = $derived(ui.overlay === 'manager' ? store.statusMessage : (store.notice ?? store.statusMessage));
</script>

<div
  class={['bar', store.mode]}
  data-testid="registration-bar"
  style:left={`${box.x}px`}
  style:top={`${box.y}px`}
  style:width={`${box.w}px`}
  style:height={`${box.h}px`}
>
  <button type="button" tabindex="0" class="b arrow" aria-label="◀" data-testid="bar-prev" onclick={() => actions.prevSlot()}>
    <svg viewBox="0 0 12 12" width="12" height="12" aria-hidden="true"><path d="M9 1.5 L2.5 6 L9 10.5 Z" /></svg>
  </button>
  <button type="button" tabindex="0" class="b arrow" aria-label="▶" data-testid="bar-next" onclick={() => actions.nextSlot()}>
    <svg viewBox="0 0 12 12" width="12" height="12" aria-hidden="true"><path d="M3 1.5 L9.5 6 L3 10.5 Z" /></svg>
  </button>
  <button
    type="button"
    tabindex="0"
    class="b slot"
    data-testid="bar-slot"
    onclick={() => ui.open('manager', store.slot)}
  >
    <span class="slot-text" data-testid="slot-label">{store.slotLabel}</span>
    {#if store.edited}<span class="dot" data-testid="edited-dot" aria-hidden="true"></span>{/if}
  </button>
  <button type="button" tabindex="0" class="b text" data-testid="bar-store" onclick={() => actions.store()}>STORE</button>
  <button type="button" tabindex="0" class="b text" data-testid="bar-manager" onclick={() => ui.open('manager', store.slot)}>MANAGER</button>
  <button type="button" tabindex="0" class="b text" data-testid="bar-settings" onclick={() => ui.open('settings', store.slot)}>SETTINGS</button>
  <div class="notice" role="status" aria-live="polite" data-testid="bar-notice">{message ?? ''}</div>
</div>

<style>
  .bar {
    position: absolute;
    box-sizing: border-box;
    display: flex;
    align-items: center;
    gap: 8px;
    color: var(--legend);
  }
  /* Dark plates let into the walnut lid */
  .b {
    height: 28px;
    box-sizing: border-box;
    border: 1px solid #000;
    border-radius: 3px;
    background: var(--panel);
    box-shadow:
      inset 0 1px 0 rgb(255 255 255 / 0.12),
      0 1px 0 rgb(255 255 255 / 0.12);
    color: var(--legend);
    font: inherit;
    font-size: 11px;
    font-weight: 500;
    letter-spacing: 0.05em;
    cursor: pointer;
    outline: none;
    flex: none;
  }
  .b:hover {
    background: var(--cap-grey);
  }
  .b:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 2px;
  }
  .arrow {
    width: 32px;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 0;
  }
  .arrow path {
    fill: var(--legend);
  }
  .slot {
    width: 280px;
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 0 10px;
    text-align: left;
    background: var(--tooltip);
    font-size: 15px;
    letter-spacing: 0.03em;
    font-variant-numeric: tabular-nums;
    white-space: pre;
  }
  /* Single: a shorter name field, and notices may take two lines */
  .single .slot {
    width: 220px;
  }
  .single .notice {
    display: -webkit-box;
    -webkit-box-orient: vertical;
    -webkit-line-clamp: 2;
    line-clamp: 2;
    white-space: normal;
    font-size: 11px;
    line-height: 13px;
  }
  .dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: var(--legend);
    flex: none;
  }
  .text {
    padding: 0 14px;
  }
  .notice {
    flex: 1;
    min-width: 0;
    text-align: right;
    padding-right: 6px;
    font-size: 13px;
    font-weight: 500;
    color: var(--legend);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
</style>
