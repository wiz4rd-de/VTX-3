<script lang="ts">
  // Registration manager (§5.4, F-5).
  import { onMount, tick } from 'svelte';
  import Overlay from '../overlay/Overlay.svelte';
  import { useApp } from '../ctx';
  import { SLOT_COUNT } from '../model';

  const { store, ui, actions } = useApp();

  let list = $state<HTMLDivElement>();
  let editing = $state<number | null>(null);
  let editText = $state('');

  // Row dragging (copy row onto row).
  const DRAG_THRESHOLD = 4; // logical px
  let pressRow: number | null = null;
  let pressX = 0;
  let pressY = 0;
  let pointerId = -1;
  let dragFrom = $state<number | null>(null);
  let dragOver = $state<number | null>(null);
  let lastX = 0;
  let lastY = 0;
  let scrollDir = 0;
  let raf = 0;

  function rowEl(slot: number): HTMLElement | null {
    return list?.querySelector<HTMLElement>(`[data-slot="${slot}"]`) ?? null;
  }

  function reveal(slot: number, block: ScrollLogicalPosition = 'nearest') {
    rowEl(slot)?.scrollIntoView({ block });
  }

  function select(slot: number) {
    ui.selectedRow = Math.min(SLOT_COUNT, Math.max(1, slot));
    reveal(ui.selectedRow);
  }

  async function startRename(slot: number) {
    if (editing !== null) commitRename();
    select(slot);
    editText = store.names[slot - 1];
    editing = slot;
    await tick();
    const input = list?.querySelector<HTMLInputElement>('input.rename');
    input?.focus();
    input?.select();
  }

  function commitRename() {
    if (editing === null) return;
    const slot = editing;
    editing = null;
    actions.rename(slot, editText); // raw text; the core normalises (§4.3)
  }

  function cancelRename() {
    editing = null;
    list?.focus();
  }

  function renameKey(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      commitRename();
      list?.focus();
    } else if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      cancelRename();
    }
  }

  function listKey(e: KeyboardEvent) {
    if (e.target !== list || e.altKey || e.ctrlKey || e.metaKey) return;
    switch (e.key) {
      case 'ArrowUp':
        select(ui.selectedRow - 1);
        break;
      case 'ArrowDown':
        select(ui.selectedRow + 1);
        break;
      case 'Home':
        select(1);
        break;
      case 'End':
        select(SLOT_COUNT);
        break;
      case 'Enter':
        actions.selectSlot(ui.selectedRow);
        break;
      default:
        return;
    }
    e.preventDefault();
  }

  function slotAt(x: number, y: number): number | null {
    const el = document.elementFromPoint(x, y)?.closest<HTMLElement>('[data-slot]');
    if (!el || !list?.contains(el)) return null;
    return Number(el.dataset.slot);
  }

  function rowDown(e: PointerEvent, slot: number) {
    if (e.button !== 0 || editing === slot) return;
    select(slot); // a single click selects
    pressRow = slot;
    pressX = e.clientX;
    pressY = e.clientY;
    pointerId = e.pointerId;
  }

  function listMove(e: PointerEvent) {
    if (pressRow === null || e.pointerId !== pointerId) return;
    lastX = e.clientX;
    lastY = e.clientY;
    if (dragFrom === null) {
      const dist = Math.hypot(e.clientX - pressX, e.clientY - pressY) / ui.scale;
      if (dist < DRAG_THRESHOLD) return;
      dragFrom = pressRow;
      list?.setPointerCapture(pointerId);
      raf = requestAnimationFrame(autoScroll);
    }
    dragOver = slotAt(e.clientX, e.clientY);
    const r = list!.getBoundingClientRect();
    const edge = 28 * ui.scale;
    scrollDir = e.clientY < r.top + edge ? -1 : e.clientY > r.bottom - edge ? 1 : 0;
  }

  function autoScroll() {
    if (dragFrom === null || !list) return;
    if (scrollDir !== 0) {
      list.scrollTop += scrollDir * 8;
      dragOver = slotAt(lastX, lastY);
    }
    raf = requestAnimationFrame(autoScroll);
  }

  function listUp(e: PointerEvent) {
    if (e.pointerId !== pointerId) return;
    if (dragFrom !== null) {
      const to = slotAt(e.clientX, e.clientY);
      if (to !== null && to !== dragFrom) {
        actions.copySlot(dragFrom, to); // dropping a row onto itself does nothing
        select(to);
      }
    }
    endDrag();
  }

  function endDrag() {
    cancelAnimationFrame(raf);
    if (list && pointerId >= 0 && list.hasPointerCapture(pointerId)) list.releasePointerCapture(pointerId);
    pressRow = null;
    dragFrom = null;
    dragOver = null;
    scrollDir = 0;
    pointerId = -1;
  }

  function listDblClick(e: MouseEvent) {
    const cell = (e.target as HTMLElement).closest<HTMLElement>('[data-cell]');
    const row = cell?.closest<HTMLElement>('[data-slot]');
    if (!cell || !row) return;
    const slot = Number(row.dataset.slot);
    if (cell.dataset.cell === 'num') actions.selectSlot(slot);
    else if (cell.dataset.cell === 'name') void startRename(slot);
  }

  onMount(() => {
    reveal(ui.selectedRow, 'center');
    // Closing the overlay commits a rename in progress (§5.4).
    return () => {
      commitRename();
      cancelAnimationFrame(raf);
    };
  });

  const notice = $derived(store.notice ?? '');
</script>

<Overlay title="Registration manager" testid="manager" initialFocus={'[data-testid="manager-list"]'}>
  <div class="body">
    <div
      bind:this={list}
      class={['list', dragFrom !== null && 'dragging']}
      role="grid"
      tabindex="0"
      aria-label="Registrations"
      aria-rowcount={SLOT_COUNT}
      aria-activedescendant={`mrow-${ui.selectedRow}`}
      data-testid="manager-list"
      onkeydown={listKey}
      onpointermove={listMove}
      onpointerup={listUp}
      onpointercancel={endDrag}
      ondblclick={listDblClick}
    >
      {#each store.names as name, i (i)}
        {@const slot = i + 1}
        <div
          id={`mrow-${slot}`}
          class={[
            'row',
            slot === store.slot && 'current',
            slot === ui.selectedRow && 'selected',
            slot === dragFrom && 'source',
            slot === dragOver && slot !== dragFrom && 'target',
          ]}
          role="row"
          tabindex="-1"
          aria-selected={slot === ui.selectedRow}
          aria-current={slot === store.slot ? 'true' : undefined}
          data-slot={slot}
          data-testid={`manager-row-${slot}`}
          onpointerdown={(e) => rowDown(e, slot)}
        >
          <div class="num" role="gridcell" data-cell="num" data-testid={`manager-num-${slot}`}>{slot}</div>
          <div class="name" role="gridcell" data-cell="name" data-testid={`manager-name-${slot}`}>
            {#if editing === slot}
              <input
                class="rename"
                type="text"
                spellcheck="false"
                autocomplete="off"
                aria-label={`Name of slot ${slot}`}
                data-testid="manager-rename"
                bind:value={editText}
                onkeydown={renameKey}
                onblur={commitRename}
                onpointerdown={(e) => e.stopPropagation()}
              />
            {:else}
              {name}
            {/if}
          </div>
        </div>
      {/each}
    </div>
    <div class="buttons">
      <button type="button" tabindex="0" class="ob" data-testid="manager-load-selected" onclick={() => actions.selectSlot(ui.selectedRow)}>Load selected</button>
      <button type="button" tabindex="0" class="ob" data-testid="manager-store-here" onclick={() => actions.storeTo(ui.selectedRow)}>Store here</button>
      <button type="button" tabindex="0" class="ob" data-testid="manager-rename-button" onclick={() => startRename(ui.selectedRow)}>Rename</button>
      <div class="gap"></div>
      <button type="button" tabindex="0" class="ob" data-testid="manager-load-file" onclick={() => actions.loadFile()}>Load file…</button>
      <button type="button" tabindex="0" class="ob" data-testid="manager-export-bank" onclick={() => actions.exportBank()}>Export bank</button>
      <button type="button" tabindex="0" class="ob" data-testid="manager-export-registration" onclick={() => actions.exportRegistration()}>Export registration</button>
      <div class="spacer"></div>
      <button type="button" tabindex="0" class="ob" data-testid="manager-close" onclick={() => ui.close()}>Close</button>
    </div>
  </div>
  <div class="notice" role="status" aria-live="polite" data-testid="manager-notice">{notice}</div>
</Overlay>

<style>
  .body {
    display: flex;
    gap: 22px;
    flex: 1;
    min-height: 0;
  }
  .list {
    flex: 1;
    min-width: 0;
    height: 312px;
    overflow-y: auto;
    border: 1px solid rgb(236 233 225 / 0.16);
    border-radius: 3px;
    background: rgb(0 0 0 / 0.22);
    outline: none;
    user-select: none;
    touch-action: none;
  }
  .list:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 2px;
  }
  .list.dragging {
    cursor: grabbing;
  }
  .row {
    display: flex;
    align-items: center;
    height: 26px;
    border-left: 3px solid transparent;
    font-size: 15px;
    font-variant-numeric: tabular-nums;
    cursor: default;
  }
  .row:nth-child(even) {
    background: rgb(236 233 225 / 0.025);
  }
  .row.current {
    border-left-color: var(--led-on);
    font-weight: 600;
  }
  .row.selected {
    background: rgb(236 233 225 / 0.16);
  }
  .row.source {
    opacity: 0.55;
  }
  .row.target {
    box-shadow: inset 0 0 0 2px var(--legend);
  }
  .num {
    width: 52px;
    padding-right: 14px;
    box-sizing: border-box;
    text-align: right;
    color: var(--legend-dim);
  }
  .row.current .num {
    color: var(--legend);
  }
  .name {
    flex: 1;
    white-space: pre;
  }
  .rename {
    width: 220px;
    height: 22px !important;
  }
  .buttons {
    display: flex;
    flex-direction: column;
    gap: 8px;
    width: 230px;
  }
  .buttons :global(button) {
    text-align: left;
  }
  .gap {
    height: 6px;
  }
  .spacer {
    flex: 1;
  }
  .notice {
    height: 22px;
    margin-top: 10px;
    font-size: 14px;
    line-height: 22px;
    white-space: nowrap;
    overflow: hidden;
  }
</style>
