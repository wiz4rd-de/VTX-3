<script lang="ts">
  // 30 × 30 panel button with an LED (§5.2): a toggle (4′, 2⅔′, ROTARY ON, SLOW/FAST) or a selector radio button.
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { BUTTON_SIZE } from '../layout';
  import { useApp } from '../ctx';
  import FootageLabel from './FootageLabel.svelte';

  let { c }: { c: PanelControl } = $props();
  const { store, ui, actions } = useApp();
  const ctl = untrack(() => c);
  const half = BUTTON_SIZE / 2;
  const isRadio = ctl.kind === 'radio';

  const on = $derived(isRadio ? store.values[ctl.param] === ctl.choice : store.values[ctl.param] === 1);
  const lit = $derived(on && store.lit);

  /** Composed-fraction legends (4′, 2⅔′). */
  const FRACTIONS: Record<string, [string, string]> = { '⅓': ['1', '3'], '⅔': ['2', '3'], '⅗': ['3', '5'] };
  const footageLegend = (() => {
    const m = /^(\d+)([⅓⅔⅗]?)′$/u.exec(ctl.label);
    return m ? { whole: m[1], frac: m[2] ? FRACTIONS[m[2]] : null } : null;
  })();

  function click() {
    if (isRadio) {
      if (!on) actions.setParam(ctl.param, ctl.choice ?? 0); // clicking the selected one changes nothing
    } else {
      actions.setParam(ctl.param, on ? 0 : 1);
    }
  }

  function enter() {
    ui.hover = { key: ctl.key, x: ctl.cx, y: ctl.cy - half - 10 };
  }

  function leave() {
    if (ui.hover?.key === ctl.key) ui.hover = null;
  }
</script>

{#if isRadio}
  <button
    type="button"
    tabindex="0"
    class="pb"
    role="radio"
    aria-checked={on}
    aria-label={ctl.aria}
    data-testid={`ctl-${ctl.key}`}
    style:left={`${ctl.cx - half}px`}
    style:top={`${ctl.cy - half}px`}
    onclick={click}
    onpointerenter={enter}
    onpointerleave={leave}
  >
    <span class={['led', lit && 'on']} data-testid={`led-${ctl.key}`} data-lit={lit}></span>
  </button>
{:else}
  <button
    type="button"
    tabindex="0"
    class="pb"
    aria-pressed={on}
    aria-label={ctl.aria}
    data-testid={`ctl-${ctl.key}`}
    style:left={`${ctl.cx - half}px`}
    style:top={`${ctl.cy - half}px`}
    onclick={click}
    onpointerenter={enter}
    onpointerleave={leave}
  >
    <span class={['led', lit && 'on']} data-testid={`led-${ctl.key}`} data-lit={lit}></span>
  </button>
{/if}
<div class="legend" style:left={`${ctl.cx - 40}px`} style:top={`${ctl.cy + half + 6}px`} aria-hidden="true">
  {#if footageLegend}
    <FootageLabel whole={footageLegend.whole} frac={footageLegend.frac} />
  {:else}
    {ctl.label}
  {/if}
</div>

<style>
  .pb {
    position: absolute;
    width: 30px;
    height: 30px;
    padding: 0;
    margin: 0;
    border: 1px solid #000;
    border-radius: 2px;
    background: var(--button);
    box-shadow:
      inset 0 1px 0 rgb(255 255 255 / 0.12),
      inset 0 -2px 0 rgb(0 0 0 / 0.35),
      0 2px 2px rgb(0 0 0 / 0.6);
    cursor: pointer;
    outline: none;
  }
  .pb:active {
    box-shadow:
      inset 0 1px 2px rgb(0 0 0 / 0.6),
      0 1px 1px rgb(0 0 0 / 0.6);
  }
  .pb:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 3px;
  }
  .led {
    position: absolute;
    left: 10px;
    top: 6px;
    width: 8px;
    height: 4px;
    border-radius: 1px;
    background: var(--led-off);
  }
  .led.on {
    background: var(--led-on);
    box-shadow: 0 0 6px var(--led-on);
  }
  .legend {
    position: absolute;
    width: 80px;
    text-align: center;
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.06em;
    color: var(--legend);
    pointer-events: none;
    white-space: nowrap;
  }
</style>
