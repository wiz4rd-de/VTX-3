<script lang="ts">
  // Typed entry for a knob or drawbar (R-U1): Enter or leaving the field commits the raw text, which the core
  // parses on the R-P3 scale (clamping out-of-range, ignoring non-numbers); Esc reverts. The field starts with the
  // core's "v shown and typed" text.
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { useApp } from '../ctx';
  import { displayValuePart } from '../text';

  let { ctl, display, x, y }: { ctl: PanelControl; display: string; x: number; y: number } = $props();
  const { store, ui, actions } = useApp();
  let text = $state(untrack(() => store.shown[ctl.param] ?? displayValuePart(display, ctl.aria)));
  let done = false;

  function finish(commit: boolean) {
    if (done) return;
    done = true;
    if (commit) actions.setParamText(ctl.param, text);
    const parent = document.querySelector<HTMLElement>(`[data-testid="ctl-${ctl.key}"]`);
    ui.typing = null;
    parent?.focus();
  }

  function keydown(e: KeyboardEvent) {
    if (e.key === 'Enter') {
      e.preventDefault();
      finish(true);
    } else if (e.key === 'Escape') {
      e.preventDefault();
      finish(false);
    }
  }

  function mount(node: HTMLInputElement) {
    node.focus();
    node.select();
  }
</script>

<input
  class="entry"
  type="text"
  inputmode="decimal"
  spellcheck="false"
  autocomplete="off"
  aria-label={`${ctl.aria} value`}
  data-testid={`entry-${ctl.key}`}
  style:left={`${x - 32}px`}
  style:top={`${y}px`}
  bind:value={text}
  onkeydown={keydown}
  onblur={() => finish(true)}
  {@attach mount}
/>

<style>
  .entry {
    position: absolute;
    z-index: 5;
    width: 64px;
    height: 20px;
    box-sizing: border-box;
    padding: 0 4px;
    border: 1px solid var(--legend);
    border-radius: 2px;
    background: var(--tooltip);
    color: var(--legend);
    font: inherit;
    font-size: 13px;
    font-variant-numeric: tabular-nums;
    text-align: center;
    outline: none;
  }
  .entry:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 1px;
  }
</style>
