<script lang="ts">
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { KNOB_SIZE } from '../layout';
  import { nonPassiveWheel, useApp } from '../ctx';
  import { paramInfo } from '../model';
  import { ValueControl } from './valueControl';
  import TypedEntry from './TypedEntry.svelte';

  let { c }: { c: PanelControl } = $props();
  const ctx = useApp();
  const { store, ui } = ctx;
  const ctl = untrack(() => c);
  const info = paramInfo(ctl.param);
  const vc = new ValueControl({ ctx, key: ctl.key, param: ctl.param, kind: 'knob', min: info.min, max: info.max });

  const value = $derived(store.values[ctl.param]);
  const display = $derived(store.displays[ctl.param] ?? '');
  /** 300° of travel, 0° = up; position = value / 127 (§5.2). */
  const angle = $derived(-150 + (300 * value) / 127);
  const centreAngle = -150 + (300 * 64) / 127;

  const TICK_IN = 26.5;
  const TICK_OUT = 29.5;
  const NUM_R = 34.5;
  const ticks = Array.from({ length: 11 }, (_, n) => {
    const a = ((-150 + 30 * n) * Math.PI) / 180;
    return {
      n,
      x1: TICK_IN * Math.sin(a),
      y1: -TICK_IN * Math.cos(a),
      x2: TICK_OUT * Math.sin(a),
      y2: -TICK_OUT * Math.cos(a),
      nx: NUM_R * Math.sin(a),
      ny: -NUM_R * Math.cos(a),
    };
  });
  const half = KNOB_SIZE / 2;

  function enter() {
    vc.pointerenter(ctl.cx, ctl.cy - half - 12);
  }
</script>

<div
  class="knob"
  role="slider"
  tabindex="0"
  aria-label={ctl.aria}
  aria-valuemin={info.min}
  aria-valuemax={info.max}
  aria-valuenow={value}
  aria-valuetext={display}
  data-testid={`ctl-${ctl.key}`}
  style:left={`${ctl.cx - half}px`}
  style:top={`${ctl.cy - half}px`}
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
  <svg class="art" viewBox="-48 -48 96 96" width="96" height="96" aria-hidden="true">
    {#each ticks as t (t.n)}
      <line class="tick" x1={t.x1} y1={t.y1} x2={t.x2} y2={t.y2} />
      <text class="num" x={t.nx} y={t.ny} text-anchor="middle" dominant-baseline="central">{t.n}</text>
    {/each}
    {#if ctl.centreMark}
      <polygon class="centre" points="0,-25.5 -3,-31.5 3,-31.5" transform={`rotate(${centreAngle})`} />
    {/if}
    <circle r="24" fill="url(#vcx3-chrome)" />
    <circle r="24" fill="none" class="rim-edge" />
    <circle r="19.5" fill="url(#vcx3-knob-face)" class="face" />
    <g transform={`rotate(${angle})`}>
      <line class="pointer" x1="0" y1="-6" x2="0" y2="-17.5" />
    </g>
  </svg>
</div>
<div class="legend" style:left={`${ctl.cx - 50}px`} style:top={`${ctl.cy + 39}px`} aria-hidden="true">{ctl.label}</div>
{#if ui.typing === ctl.key}
  <TypedEntry {ctl} {display} x={ctl.cx} y={ctl.cy + 37} />
{/if}

<style>
  .knob {
    position: absolute;
    width: 48px;
    height: 48px;
    border-radius: 50%;
    cursor: ns-resize;
    touch-action: none;
    outline: none;
  }
  .knob:focus-visible {
    outline: 2px solid var(--legend);
    outline-offset: 3px;
  }
  .art {
    position: absolute;
    left: -24px;
    top: -24px;
    overflow: visible;
    pointer-events: none;
  }
  .tick {
    stroke: var(--legend);
    stroke-width: 1;
  }
  .num {
    fill: var(--legend);
    font-size: 8px;
    font-weight: 500;
    font-variant-numeric: tabular-nums;
  }
  .centre {
    fill: var(--legend);
  }
  .rim-edge {
    stroke: #000;
    stroke-opacity: 0.55;
    stroke-width: 1;
  }
  .face {
    stroke: #000;
    stroke-opacity: 0.7;
    stroke-width: 1;
  }
  .pointer {
    stroke: var(--pointer);
    stroke-width: 2.4;
    stroke-linecap: round;
  }
  .legend {
    position: absolute;
    width: 100px;
    text-align: center;
    font-size: 12px;
    font-weight: 600;
    letter-spacing: 0.08em;
    color: var(--legend);
    pointer-events: none;
    white-space: nowrap;
  }
</style>
