<script lang="ts">
  // One Service trim (§5.5): a number field showing the core's "Shown as" text, with Reset. Enter or leaving the
  // field sends the typed text; the core rounds it to the step and clamps it, or ignores a non-number, and the
  // field shows the core's text again (so a non-number reverts). Up / Down change it by one step; Esc closes.
  import { untrack } from 'svelte';
  import type { TrimInfo } from '../model';
  import { clamp } from '../model';
  import { useApp } from '../ctx';

  let { t }: { t: TrimInfo } = $props();
  const { store, ui, actions, inflight } = useApp();
  const trim = untrack(() => t);

  const shownText = $derived(store.displays[trim.id] ?? '');
  let editing = $state(false);
  let text = $state('');

  function commit() {
    if (!editing) return;
    editing = false;
    if (text !== shownText) actions.setParamText(trim.id, text);
  }

  function step(delta: number) {
    const base = inflight.base(trim.id);
    const v = clamp(base + delta, trim.min, trim.max);
    if (v === base) return;
    inflight.sent(trim.id, v);
    actions.setParam(trim.id, v);
  }

  function keydown(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      commit();
    } else if (e.key === 'Escape') {
      e.preventDefault();
      editing = false;
      ui.close();
    } else if ((e.key === 'ArrowUp' || e.key === 'ArrowDown') && !e.altKey && !e.ctrlKey && !e.metaKey) {
      e.preventDefault();
      editing = false;
      step(e.key === 'ArrowUp' ? 1 : -1);
    }
  }
</script>

<div class="row" data-testid={`trim-${trim.id}`}>
  <label for={`trim-input-${trim.id}`}>{trim.label}</label>
  <input
    id={`trim-input-${trim.id}`}
    type="text"
    inputmode="decimal"
    spellcheck="false"
    autocomplete="off"
    data-testid={`trim-input-${trim.id}`}
    value={editing ? text : shownText}
    oninput={(e) => {
      text = e.currentTarget.value;
      editing = true;
    }}
    onkeydown={keydown}
    onblur={commit}
  />
  <button
    type="button"
    tabindex="0"
    class="ob"
    aria-label={`Reset ${trim.label}`}
    data-testid={`trim-reset-${trim.id}`}
    onclick={() => actions.resetTrim(trim.id)}
  >
    Reset
  </button>
</div>

<style>
  .row {
    display: flex;
    align-items: center;
    gap: 12px;
    height: 38px;
  }
  label {
    width: 300px;
  }
  input {
    width: 150px;
    text-align: right;
  }
</style>
