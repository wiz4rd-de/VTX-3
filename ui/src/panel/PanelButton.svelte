<script lang="ts">
  // Tall rocker-style panel switch with a round LED (§5.2): an ivory toggle (percussion, rotary) or a grey selector
  // radio button.
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { BUTTON_H, BUTTON_W } from '../layout';
  import { useApp } from '../ctx';
  import FootageLabel from './FootageLabel.svelte';

  let { c }: { c: PanelControl } = $props();
  const { store, ui, actions } = useApp();
  const ctl = untrack(() => c);
  const left = ctl.cx - BUTTON_W / 2;
  const top = ctl.cy - BUTTON_H / 2;
  const isRadio = ctl.kind === 'radio';

  /** Strokes of the printed numeral of a preset button (I, II, III). */
  const numeral = isRadio ? (ctl.choice ?? 0) : 0;

  const on = $derived(isRadio ? store.values[ctl.param] === ctl.choice : store.values[ctl.param] === 1);
  const lit = $derived(on && store.lit);

  /** Composed-fraction legends (4′, 2⅔′). */
  const FRACTIONS: Record<string, [string, string]> = { '⅓': ['1', '3'], '⅔': ['2', '3'], '⅗': ['3', '5'] };
  const footageLegend = (() => {
    const m = /^(\d+)([⅓⅔⅗]?)′$/u.exec(ctl.label ?? '');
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
    ui.hover = { key: ctl.key, x: ctl.cx, y: top - 6 };
  }

  function leave() {
    if (ui.hover?.key === ctl.key) ui.hover = null;
  }
</script>

{#snippet key()}
  <svg class="key" width={BUTTON_W} height={BUTTON_H} viewBox={`0 0 ${BUTTON_W} ${BUTTON_H}`} aria-hidden="true">
    <rect class="base" width="38" height="64" rx="3" />
    <!-- LED shelf, ridge, and the raised key with its bevels -->
    <path d="M0 3 Q0 0 3 0 H35 Q38 0 38 3 V19 H0 Z" fill="#fff" fill-opacity="0.08" />
    <path d="M0 19 H38 V22 H0 Z" fill="#000" fill-opacity="0.2" />
    <path d="M0 22 L5 25 V55 L0 61 Z" fill="#fff" fill-opacity="0.3" />
    <path d="M38 22 L34 25 V55 L38 61 Z" fill="#000" fill-opacity="0.16" />
    <path d="M5 55 H34 L38 61 Q38 64 35 64 H3 Q0 64 0 61 Z" fill="#000" fill-opacity="0.2" />
    <rect x="5" y="25" width="29" height="30" fill="url(#vtx3-key)" />
    <path d="M5 25 H34" stroke="#fff" stroke-opacity="0.35" />
    <circle cx="19" cy="10" r="6" fill="#000" fill-opacity="0.45" />
    <circle cx="19" cy="10" r="4.8" fill="#000" fill-opacity="0.8" />
  </svg>
{/snippet}

{#if isRadio}
  <button
    type="button"
    tabindex="0"
    class={['pb', ctl.cap]}
    role="radio"
    aria-checked={on}
    aria-label={ctl.aria}
    data-testid={`ctl-${ctl.key}`}
    style:left={`${left}px`}
    style:top={`${top}px`}
    onclick={click}
    onpointerenter={enter}
    onpointerleave={leave}
  >
    {@render key()}
    <span class={['led', lit && 'on']} data-testid={`led-${ctl.key}`} data-lit={lit}></span>
  </button>
{:else}
  <button
    type="button"
    tabindex="0"
    class={['pb', ctl.cap]}
    aria-pressed={on}
    aria-label={ctl.aria}
    data-testid={`ctl-${ctl.key}`}
    style:left={`${left}px`}
    style:top={`${top}px`}
    onclick={click}
    onpointerenter={enter}
    onpointerleave={leave}
  >
    {@render key()}
    <span class={['led', lit && 'on']} data-testid={`led-${ctl.key}`} data-lit={lit}></span>
  </button>
{/if}
{#if ctl.label !== null}
  <div class="legend" style:left={`${ctl.cx - 40}px`} style:top={`${top + BUTTON_H + 9}px`} aria-hidden="true">
    {#if footageLegend}
      <FootageLabel whole={footageLegend.whole} frac={footageLegend.frac} />
    {:else if isRadio}
      <!-- Roman numeral with one serif across all strokes, as printed on the panel -->
      <svg width={6 + 4 * numeral} height="10" viewBox={`0 0 ${6 + 4 * numeral} 10`}>
        <path d={`M1 0.75 H${5 + 4 * numeral} M1 9.25 H${5 + 4 * numeral}`} />
        {#each { length: numeral } as _, i (i)}
          <path class="stroke" d={`M${5 + 4 * i} 0 V10`} />
        {/each}
      </svg>
    {:else}
      {ctl.label}
    {/if}
  </div>
{/if}

<style>
  .pb {
    position: absolute;
    width: 38px;
    height: 64px;
    padding: 0;
    margin: 0;
    border: 0;
    border-radius: 3px;
    background: none;
    /* the cut-out the switch sits in */
    box-shadow:
      0 0 0 3px rgb(0 0 0 / 0.88),
      0 0 0 4px rgb(255 255 255 / 0.07);
    cursor: pointer;
    outline: none;
  }
  .key {
    position: absolute;
    left: 0;
    top: 0;
  }
  .grey .base {
    fill: var(--cap-grey);
  }
  .ivory .base {
    fill: var(--cap-ivory);
  }
  .pb:active .key,
  .pb:active .led {
    transform: translateY(1px);
  }
  .pb:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 5px;
  }
  .led {
    position: absolute;
    left: 15px;
    top: 6px;
    width: 8px;
    height: 8px;
    border-radius: 50%;
    background: radial-gradient(circle at 35% 30%, rgb(255 255 255 / 0.35), transparent 45%) var(--led-off);
  }
  .led.on {
    background: radial-gradient(circle at 45% 40%, rgb(255 255 255 / 0.75), transparent 55%) var(--led-on);
    box-shadow:
      0 0 4px 1px var(--led-on),
      0 0 12px 2px rgb(255 42 63 / 0.55);
  }
  .legend {
    position: absolute;
    width: 80px;
    text-align: center;
    font-size: 11px;
    line-height: 13px;
    font-weight: 500;
    letter-spacing: 0.03em;
    color: var(--legend);
    pointer-events: none;
    white-space: nowrap;
  }
  .legend svg {
    display: inline-block;
    vertical-align: top;
    margin-top: 1px;
  }
  .legend path {
    fill: none;
    stroke: var(--legend);
    stroke-width: 1.2;
  }
  .legend path.stroke {
    stroke-width: 1.8;
  }
</style>
