<script lang="ts">
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { DRAWBAR_CAP_H, DRAWBAR_STEP, DRAWBAR_TRAVEL, DRAWBAR_W } from '../layout';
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

  /** Space above the slot inside the hit area. */
  const TOP = 8;
  const value = $derived(store.values[ctl.param]);
  const display = $derived(store.displays[ctl.param] ?? '');
  const shaft = $derived(value * DRAWBAR_STEP);
  /** Shaft numbers 1..value are visible; number n sits (value - n) steps below the slot. */
  const numbers = $derived(Array.from({ length: value }, (_, i) => i + 1));

  function enter() {
    vc.pointerenter(ctl.cx, ctl.cy - 14);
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
  style:top={`${ctl.cy - TOP}px`}
  style:height={`${TOP + DRAWBAR_TRAVEL + DRAWBAR_CAP_H + 4}px`}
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
  <div class="slot" style:top={`${TOP - 6}px`}></div>
  <div class="shaft" style:top={`${TOP}px`} style:height={`${shaft}px`}>
    {#each numbers as n (n)}
      <span class="n" style:top={`${(value - n) * DRAWBAR_STEP}px`}>{n}</span>
    {/each}
  </div>
  <div class={['cap', footage.cap]} style:top={`${TOP + shaft}px`}>
    <FootageLabel whole={footage.whole} frac={footage.frac} />
  </div>
</div>
{#if ui.typing === ctl.key}
  <TypedEntry {ctl} {display} x={ctl.cx} y={ctl.cy - 32} />
{/if}

<style>
  .drawbar {
    position: absolute;
    width: 28px;
    cursor: ns-resize;
    touch-action: none;
    outline: none;
  }
  .drawbar:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 3px;
  }
  .slot {
    position: absolute;
    left: -3px;
    width: 34px;
    height: 6px;
    border-radius: 2px;
    background: #000;
    box-shadow: inset 0 1px 2px #000, 0 1px 0 rgb(255 255 255 / 0.08);
  }
  .shaft {
    position: absolute;
    left: 7px;
    width: 14px;
    overflow: hidden;
    background: var(--shaft);
    box-shadow: inset 2px 0 2px rgb(255 255 255 / 0.35), inset -2px 0 3px rgb(0 0 0 / 0.35);
  }
  .n {
    position: absolute;
    left: 0;
    width: 14px;
    height: 30px;
    line-height: 30px;
    text-align: center;
    font-size: 12px;
    font-weight: 600;
    font-variant-numeric: tabular-nums;
    color: var(--panel);
    border-bottom: 1px solid rgb(0 0 0 / 0.25);
    box-sizing: border-box;
  }
  .cap {
    position: absolute;
    left: 0;
    width: 28px;
    height: 40px;
    box-sizing: border-box;
    border-radius: 3px 3px 5px 5px;
    display: flex;
    align-items: flex-end;
    justify-content: center;
    padding-bottom: 6px;
    font-size: 13px;
    font-weight: 600;
    box-shadow:
      inset 0 2px 0 rgb(255 255 255 / 0.22),
      inset 0 -8px 6px rgb(0 0 0 / 0.22),
      0 2px 3px rgb(0 0 0 / 0.6);
  }
  .cap.brown {
    background: var(--cap-brown);
    color: var(--legend);
  }
  .cap.ivory {
    background: var(--cap-ivory);
    color: var(--panel);
  }
</style>
