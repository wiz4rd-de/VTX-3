<script lang="ts">
  import { untrack } from 'svelte';
  import type { PanelControl } from '../layout';
  import { KNOB_LARGE, KNOB_SMALL } from '../layout';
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

  const size = ctl.size ?? KNOB_SMALL;
  const large = size === KNOB_LARGE;
  const half = size / 2;
  /** The cap is seen slightly from the front: its top sits a little above the skirt. */
  const LIFT = large ? 4 : 3;
  const R = half - 1;
  const FACE = large ? R - 2 : R - 3;
  /** Eleven scale ticks around the knob, without numbers. */
  const ticks = Array.from({ length: 11 }, (_, n) => {
    const a = ((-150 + 30 * n) * Math.PI) / 180;
    const r1 = half + 3;
    const r2 = half + (large ? 9 : 7);
    return { n, x1: r1 * Math.sin(a), y1: -r1 * Math.cos(a), x2: r2 * Math.sin(a), y2: -r2 * Math.cos(a) };
  });
  /** Fluted outline of the small knobs; the large ones are smooth. */
  function outline(r: number): string {
    const flutes = 18;
    const p = Array.from({ length: flutes * 2 }, (_, i) => {
      const a = (i * Math.PI) / flutes;
      const q = i % 2 === 0 ? r : r - 1.3;
      return `${(q * Math.sin(a)).toFixed(2)} ${(-q * Math.cos(a)).toFixed(2)}`;
    });
    return `M${p.join(' L')} Z`;
  }
  const skirt = outline(R);
  const face = outline(FACE);
  const view = half + 14;

  function enter() {
    vc.pointerenter(ctl.cx, ctl.cy - half - 10);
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
  style:width={`${size}px`}
  style:height={`${size}px`}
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
  <svg
    class="art"
    viewBox={`${-view} ${-view} ${2 * view} ${2 * view}`}
    width={2 * view}
    height={2 * view}
    style:left={`${half - view}px`}
    style:top={`${half - view}px`}
    aria-hidden="true"
  >
    {#each ticks as t (t.n)}
      <line class="tick" x1={t.x1} y1={t.y1} x2={t.x2} y2={t.y2} />
    {/each}
    <ellipse class="shadow" cx="5" cy="5" rx={R + 2} ry={R} />
    {#if large}
      <circle class="body" r={R} />
      <circle class="body" cy={-LIFT} r={FACE} />
      <circle cy={-LIFT} r={FACE} fill="url(#vtx3-knob-face)" stroke="url(#vtx3-knob-edge)" />
    {:else}
      <path class="body" d={skirt} transform={`rotate(${angle})`} />
      <g transform={`translate(0 ${-LIFT})`}>
        <path class="body" d={face} transform={`rotate(${angle})`} />
        <circle r={FACE - 1} fill="url(#vtx3-knob-face)" stroke="url(#vtx3-knob-edge)" />
      </g>
    {/if}
    <g transform={`translate(0 ${-LIFT}) rotate(${angle})`}>
      <line class="pointer" x1="0" y1={large ? -3 : 0} x2="0" y2={-FACE + 0.5} />
    </g>
  </svg>
</div>
<div class="legend" style:left={`${ctl.cx - 50}px`} style:top={`${large ? 434 : ctl.cy + 32}px`} aria-hidden="true">{ctl.label}</div>
{#if ui.typing === ctl.key}
  <TypedEntry {ctl} {display} x={ctl.cx} y={large ? ctl.cy + 36 : ctl.cy + 28} />
{/if}

<style>
  .knob {
    position: absolute;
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
    overflow: visible;
    pointer-events: none;
  }
  .tick {
    stroke: var(--legend);
    stroke-width: 1;
    stroke-opacity: 0.9;
  }
  .shadow {
    fill: #000;
    fill-opacity: 0.4;
  }
  .body {
    fill: var(--knob);
  }
  .pointer {
    stroke: var(--pointer);
    stroke-width: 1.8;
    stroke-linecap: butt;
  }
  .legend {
    position: absolute;
    width: 100px;
    text-align: center;
    font-size: 11px;
    line-height: 13px;
    font-weight: 500;
    letter-spacing: 0.03em;
    word-spacing: 0.15em;
    color: var(--legend);
    pointer-events: none;
    white-space: nowrap;
  }
</style>
