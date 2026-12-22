<script lang="ts">
  // Static vector artwork (§11): walnut lid, end cheeks and rail, the two charcoal panel plates with the step between
  // them, the dark drawbar openings, and the shared gradients of the controls. No raster images.
  import { useApp } from '../ctx';
  import {
    BOXES,
    CANVAS_H,
    CANVAS_W,
    CHEEK_W,
    DRAWBAR_CAP_H,
    DRAWBAR_REST,
    LID_H,
    PANEL_BOTTOM,
    STEP_Y,
    panelRight,
  } from '../layout';

  const { store } = useApp();
  const right = $derived(panelRight(store.mode));
  const plateW = $derived(right - CHEEK_W);
  const openings = $derived(store.mode === 'dual' ? [BOXES.upper, BOXES.lower] : [BOXES.upper]);

  const LIP_Y = 56;
  const INNER_W = CANVAS_W - 2 * CHEEK_W;
  const OPENING_H = DRAWBAR_REST + DRAWBAR_CAP_H - 4;

  interface Grain {
    d: string;
    w: number;
    o: number;
    light: boolean;
  }

  // Deterministic walnut grain: long, gently waving strokes of varying width along one axis.
  function grain(x: number, y: number, len: number, across: number, count: number, seed: number, vertical: boolean): Grain[] {
    let s = seed;
    const rnd = () => {
      s = (s * 1103515245 + 12345) & 0x7fffffff;
      return s / 0x7fffffff;
    };
    const point = (along: number, off: number) =>
      vertical ? `${(x + off).toFixed(2)} ${(y + along).toFixed(1)}` : `${(x + along).toFixed(1)} ${(y + off).toFixed(2)}`;
    return Array.from({ length: count }, () => {
      const start = rnd() < 0.5 ? 0 : rnd() * len * 0.7;
      const end = Math.min(len, start + len * (0.3 + rnd() * 0.7));
      const off = rnd() * across;
      const slope = (rnd() - 0.5) * across * 0.12;
      const step = 60 + rnd() * 60;
      let d = `M${point(start, off)}`;
      for (let a = start; a < end; a += step) {
        const t = (a + step - start) / len;
        const wave = (rnd() - 0.5) * 2.4;
        d += ` Q${point(a + step / 2, off + slope * t + wave * 1.4)} ${point(Math.min(end, a + step), off + slope * t + wave * 0.4)}`;
      }
      return { d, w: 0.4 + rnd() * rnd() * 1.8, o: 0.07 + rnd() * 0.2, light: rnd() < 0.2 };
    });
  }

  const lid = grain(CHEEK_W, 0, INNER_W, LIP_Y, 80, 11, false);
  const fascia = grain(CHEEK_W, LID_H, INNER_W, PANEL_BOTTOM - LID_H, 420, 5, false);
  const cheeks = [
    { x: 0, seam: CHEEK_W - 2, grain: grain(1, 0, CANVAS_H, CHEEK_W - 4, 44, 7, true) },
    { x: CANVAS_W - CHEEK_W, seam: CANVAS_W - CHEEK_W, grain: grain(CANVAS_W - CHEEK_W + 3, 0, CANVAS_H, CHEEK_W - 4, 44, 19, true) },
  ];
</script>

{#snippet strokes(list: Grain[])}
  {#each list as g (g.d)}
    <path class={['grain', g.light && 'light']} d={g.d} stroke-width={g.w} stroke-opacity={g.light ? g.o * 0.25 : g.o} />
  {/each}
{/snippet}

<svg class="art" width={CANVAS_W} height={CANVAS_H} viewBox={`0 0 ${CANVAS_W} ${CANVAS_H}`} aria-hidden="true">
  <defs>
    <linearGradient id="vtx3-down" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#000" stop-opacity="0.75" />
      <stop offset="1" stop-color="#000" stop-opacity="0" />
    </linearGradient>
    <linearGradient id="vtx3-lid" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#000" stop-opacity="0.22" />
      <stop offset="0.6" stop-color="#fff" stop-opacity="0.03" />
      <stop offset="1" stop-color="#fff" stop-opacity="0.05" />
    </linearGradient>
    <linearGradient id="vtx3-cheek" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#000" stop-opacity="0.5" />
      <stop offset="0.3" stop-color="#fff" stop-opacity="0.04" />
      <stop offset="0.7" stop-color="#000" stop-opacity="0.05" />
      <stop offset="1" stop-color="#000" stop-opacity="0.45" />
    </linearGradient>
    <radialGradient id="vtx3-sheen" cx="0.3" cy="0.1" r="0.95">
      <stop offset="0" stop-color="#fff" stop-opacity="0.07" />
      <stop offset="0.6" stop-color="#fff" stop-opacity="0.01" />
      <stop offset="1" stop-color="#000" stop-opacity="0.1" />
    </radialGradient>
    <linearGradient id="vtx3-knob-face" x1="0.05" y1="0.2" x2="0.95" y2="0.85">
      <stop offset="0" stop-color="#fff" stop-opacity="0.34" />
      <stop offset="0.25" stop-color="#fff" stop-opacity="0.16" />
      <stop offset="1" stop-color="#fff" stop-opacity="0.05" />
    </linearGradient>
    <linearGradient id="vtx3-knob-edge" x1="0" y1="0.3" x2="1" y2="0.7">
      <stop offset="0" stop-color="#fff" stop-opacity="0.75" />
      <stop offset="0.3" stop-color="#fff" stop-opacity="0.12" />
      <stop offset="1" stop-color="#fff" stop-opacity="0.04" />
    </linearGradient>
    <linearGradient id="vtx3-cap-top" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#fff" stop-opacity="0.16" />
      <stop offset="0.6" stop-color="#fff" stop-opacity="0.06" />
      <stop offset="1" stop-color="#000" stop-opacity="0.24" />
    </linearGradient>
    <linearGradient id="vtx3-cap-lip" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#fff" stop-opacity="0.3" />
      <stop offset="1" stop-color="#fff" stop-opacity="0.05" />
    </linearGradient>
    <linearGradient id="vtx3-cap-front" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#000" stop-opacity="0.24" />
      <stop offset="0.7" stop-color="#000" stop-opacity="0.12" />
      <stop offset="1" stop-color="#000" stop-opacity="0.3" />
    </linearGradient>
    <linearGradient id="vtx3-key" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#fff" stop-opacity="0.14" />
      <stop offset="1" stop-color="#000" stop-opacity="0.08" />
    </linearGradient>
  </defs>

  <!-- Walnut body: lid with its front lip, fascia right of the panel (Single), rail below -->
  <rect class="wood" x="0" y="0" width={CANVAS_W} height={CANVAS_H} />
  {@render strokes(lid)}
  <rect fill="url(#vtx3-lid)" x={CHEEK_W} y="0" width={INNER_W} height={LIP_Y} />
  {#if store.mode === 'single'}
    {@render strokes(fascia)}
  {/if}
  <rect x={CHEEK_W} y={LIP_Y} width={INNER_W} height={LID_H - LIP_Y} fill="#000" fill-opacity="0.48" />
  <rect x={CHEEK_W} y={LIP_Y - 1} width={INNER_W} height="1.5" fill="#fff" fill-opacity="0.2" />
  <rect x={CHEEK_W} y={PANEL_BOTTOM} width={INNER_W} height={CANVAS_H - PANEL_BOTTOM} fill="#000" fill-opacity="0.42" />

  <!-- Upper and lower plate with the step between them -->
  <rect class="panel" x={CHEEK_W} y={LID_H} width={plateW} height={PANEL_BOTTOM - LID_H} />
  <rect fill="url(#vtx3-sheen)" x={CHEEK_W} y={LID_H} width={plateW} height={STEP_Y - LID_H} />
  <rect fill="url(#vtx3-sheen)" x={CHEEK_W} y={STEP_Y} width={plateW} height={PANEL_BOTTOM - STEP_Y} />
  <rect x={CHEEK_W} y={STEP_Y - 2} width={plateW} height="1" fill="#fff" fill-opacity="0.16" />
  <rect x={CHEEK_W} y={STEP_Y - 1} width={plateW} height="2.5" fill="#000" fill-opacity="0.85" />
  <rect fill="url(#vtx3-down)" fill-opacity="0.55" x={CHEEK_W} y={STEP_Y + 1.5} width={plateW} height="9" />
  <rect x={CHEEK_W} y={PANEL_BOTTOM - 1} width={plateW} height="1" fill="#fff" fill-opacity="0.12" />
  <rect x={CHEEK_W} y={PANEL_BOTTOM} width={plateW} height="2" fill="#000" fill-opacity="0.8" />
  {#if store.mode === 'single'}
    <rect x={right - 1} y={LID_H} width="1" height={PANEL_BOTTOM - LID_H} fill="#fff" fill-opacity="0.12" />
    <rect x={right} y={LID_H} width="3" height={PANEL_BOTTOM - LID_H} fill="#000" fill-opacity="0.75" />
  {/if}

  {#each openings as o (o.x)}
    <rect class="opening" x={o.x} y={LID_H} width={o.w} height={OPENING_H} />
    <rect x={o.x} y={LID_H + OPENING_H} width={o.w} height="1" fill="#fff" fill-opacity="0.1" />
  {/each}
  <!-- Shadow the lid casts on everything below it -->
  <rect fill="url(#vtx3-down)" x={CHEEK_W} y={LID_H} width={INNER_W} height="16" />

  {#each cheeks as c (c.x)}
    <rect class="wood" x={c.x} y="0" width={CHEEK_W} height={CANVAS_H} />
    {@render strokes(c.grain)}
    <rect fill="url(#vtx3-cheek)" x={c.x} y="0" width={CHEEK_W} height={CANVAS_H} />
    <rect x={c.seam} y="0" width="2" height={CANVAS_H} fill="#000" fill-opacity="0.8" />
  {/each}
</svg>

<style>
  .art {
    position: absolute;
    left: 0;
    top: 0;
    pointer-events: none;
  }
  .panel {
    fill: var(--panel);
  }
  .wood {
    fill: var(--wood);
  }
  .opening {
    fill: #000;
    fill-opacity: 0.82;
  }
  .grain {
    fill: none;
    stroke: #000;
  }
  .grain.light {
    stroke: #fff;
  }
</style>
