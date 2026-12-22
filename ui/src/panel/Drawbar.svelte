<script lang="ts">
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { DRAWBAR_CAP_H, DRAWBAR_REST, DRAWBAR_STEP, DRAWBAR_TRAVEL, DRAWBAR_W } from '../layout';
  import { nonPassiveWheel, useApp } from '../ctx';
  import { FOOTAGES, paramInfo } from '../model';
  import { ValueControl } from './valueControl';
  import FootageLabel from './FootageLabel.svelte';
  import TypedEntry from './TypedEntry.svelte';

  let { c }: { c: PanelControl } = $props();
  const ctx = useApp();
  const { store, ui } = ctx;
  const ctl = untrack(() => c);
  const info = paramInfo(ctl.param);
  const footage = FOOTAGES[ctl.footage ?? 0];
  const vc = new ValueControl({ ctx, key: ctl.key, param: ctl.param, kind: 'drawbar', min: info.min, max: info.max });

  const value = $derived(store.values[ctl.param]);
  const display = $derived(store.displays[ctl.param] ?? '');
  const shaft = $derived(DRAWBAR_REST + value * DRAWBAR_STEP);
  /** Shaft numbers 1..value are visible; 1 next to the cap, the current value under the lid. */
  const numbers = $derived(Array.from({ length: value }, (_, i) => i + 1));

  const TOP = 'M3 3 Q3 0 6 0 H39 Q42 0 42 3 V34 H3 Z';
  const FRONT = 'M1 31 Q1 28 4 28 H41 Q44 28 44 31 L45 62 Q45 68 40 68 H5 Q0 68 0 62 Z';
  const LIP = 'M1 31 Q1 28 4 28 H41 Q44 28 44 31 L44.3 40 H0.7 Z';
  const FACE = 'M0.7 40 H44.3 L45 62 Q45 68 40 68 H5 Q0 68 0 62 Z';

  function enter() {
    vc.pointerenter(ctl.cx, ctl.cy - 4);
  }
</script>

<div
  class="drawbar"
  role="slider"
  tabindex="0"
  aria-label={ctl.aria}
  aria-orientation="vertical"
  aria-valuemin={info.min}
  aria-valuemax={info.max}
  aria-valuenow={value}
  aria-valuetext={display}
  data-testid={`ctl-${ctl.key}`}
  data-value={value}
  style:left={`${ctl.cx - DRAWBAR_W / 2}px`}
  style:top={`${ctl.cy}px`}
  style:height={`${DRAWBAR_REST + DRAWBAR_TRAVEL + DRAWBAR_CAP_H}px`}
  onpointerdown={(e) => {
    enter();
    vc.pointerdown(e);
  }}
  onpointermove={vc.pointermove}
  onpointerup={vc.pointerup}
  onpointercancel={vc.pointerup}
  onlostpointercapture={vc.pointerup}
  onpointerenter={enter}
  onpointerleave={vc.pointerleave}
  ondblclick={vc.dblclick}
  onkeydown={vc.keydown}
  oncontextmenu={(e) => e.preventDefault()}
  {@attach nonPassiveWheel(vc.wheelHandler)}
>
  <div class="shaft" style:height={`${shaft}px`}>
    {#each numbers as n (n)}
      <span class="n" style:top={`${(value - n) * DRAWBAR_STEP}px`}>{n}</span>
    {/each}
    <span class="zero"></span>
  </div>
  <div class={['cap', footage.cap]} style:top={`${shaft}px`}>
    <!-- Flat top, raised lip, sloping front face -->
    <svg width={DRAWBAR_W} height={DRAWBAR_CAP_H} viewBox={`0 0 ${DRAWBAR_W} ${DRAWBAR_CAP_H}`} aria-hidden="true">
      <path class="base" d={TOP} />
      <path d={TOP} fill="url(#vtx3-cap-top)" />
      <path class="base" d={FRONT} />
      <path d={LIP} fill="url(#vtx3-cap-lip)" />
      <path d={FACE} fill="url(#vtx3-cap-front)" />
      <path class="edge" d="M1.5 40.5 H43.5" />
      <path class="side" d="M1 32 V60" />
    </svg>
    <span class="foot"><FootageLabel whole={footage.whole} frac={footage.frac} /></span>
  </div>
</div>
{#if ui.typing === ctl.key}
  <TypedEntry {ctl} {display} x={ctl.cx} y={ctl.cy + 2} />
{/if}

<style>
  .drawbar {
    position: absolute;
    width: 45px;
    cursor: ns-resize;
    touch-action: none;
    outline: none;
  }
  .drawbar:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 2px;
  }
  .shaft {
    position: absolute;
    left: 6px;
    top: 0;
    width: 33px;
    overflow: hidden;
    background: linear-gradient(
      90deg,
      rgb(255 255 255 / 0.16) 0 1px,
      rgb(0 0 0 / 0.35) 1px 4px,
      transparent 4px 28px,
      rgb(255 255 255 / 0.2) 28px 29px,
      rgb(0 0 0 / 0.35) 29px 32px,
      rgb(255 255 255 / 0.12) 32px
    );
    background-color: var(--shaft);
    box-shadow: 4px 0 5px rgb(0 0 0 / 0.45), -2px 0 3px rgb(0 0 0 / 0.35);
  }
  .shaft::after {
    /* the lid's shadow */
    content: '';
    position: absolute;
    inset: 0 0 auto;
    height: 10px;
    background: linear-gradient(rgb(0 0 0 / 0.7), transparent);
  }
  .n {
    position: absolute;
    left: 0;
    width: 33px;
    height: 20px;
    line-height: 21px;
    text-align: center;
    font-size: 16px;
    font-weight: 600;
    font-variant-numeric: tabular-nums;
    color: var(--legend);
  }
  .zero {
    position: absolute;
    left: 16px;
    bottom: 0;
    width: 1.5px;
    height: 5px;
    background: var(--legend);
  }
  .cap {
    position: absolute;
    left: 0;
    width: 45px;
    height: 68px;
    filter: drop-shadow(3px 4px 3px rgb(0 0 0 / 0.5));
  }
  .cap svg {
    position: absolute;
    left: 0;
    top: 0;
  }
  .foot {
    position: absolute;
    left: 0;
    right: 0;
    top: 44px;
    line-height: 18px;
    text-align: center;
    font-size: 14px;
    font-weight: 500;
  }
  .edge {
    stroke: #fff;
    stroke-opacity: 0.35;
    stroke-width: 1;
  }
  .side {
    stroke: #fff;
    stroke-opacity: 0.18;
    stroke-width: 1;
  }
  .cap.grey {
    color: var(--legend);
  }
  .cap.grey .base {
    fill: var(--cap-grey);
  }
  .cap.ivory {
    color: var(--knob);
  }
  .cap.ivory .base {
    fill: var(--cap-ivory);
  }
</style>
