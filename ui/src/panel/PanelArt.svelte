<script lang="ts">
  // Static vector artwork: dark wood end cheeks with a flat grain texture, the flat black panel, section rules,
  // and the shared gradients for the chrome knob rims (§11). No raster images.
  import { BOXES, CANVAS_H, CANVAS_W } from '../layout';

  const CHEEK_W = 16;
  const PANEL_TOP = 58;

  // Deterministic grain: a few gently waving vertical strokes per cheek.
  function grain(x0: number, seed: number): string[] {
    const paths: string[] = [];
    let s = seed;
    const rnd = () => {
      s = (s * 1103515245 + 12345) & 0x7fffffff;
      return s / 0x7fffffff;
    };
    for (let i = 0; i < 7; i++) {
      const x = x0 + 1.5 + i * 2 + rnd() * 1.2;
      let d = `M${x.toFixed(2)} 0`;
      for (let y = 40; y <= CANVAS_H + 40; y += 40) {
        const dx = (rnd() - 0.5) * 2.2;
        d += ` Q${(x + dx * 1.6).toFixed(2)} ${y - 20} ${(x + dx).toFixed(2)} ${y}`;
      }
      paths.push(d);
    }
    return paths;
  }

  const left = grain(0, 7);
  const right = grain(CANVAS_W - CHEEK_W, 19);
  const rules = [
    (BOXES.master.x + BOXES.master.w + BOXES.tone.x) / 2,
    (BOXES.tone.x + BOXES.tone.w + BOXES.percussion.x) / 2,
    (BOXES.percussion.x + BOXES.percussion.w + BOXES.upper.x) / 2,
    (BOXES.upper.x + BOXES.upper.w + BOXES.lower.x) / 2,
    (BOXES.lower.x + BOXES.lower.w + BOXES.rotary.x) / 2,
  ];
</script>

<svg class="art" width={CANVAS_W} height={CANVAS_H} viewBox={`0 0 ${CANVAS_W} ${CANVAS_H}`} aria-hidden="true">
  <defs>
    <linearGradient id="vcx3-chrome" x1="0" y1="0" x2="0.35" y2="1">
      <stop offset="0" style="stop-color: var(--legend)" />
      <stop offset="0.45" style="stop-color: var(--knob-rim)" />
      <stop offset="0.55" style="stop-color: var(--knob-rim)" />
      <stop offset="1" style="stop-color: var(--button)" />
    </linearGradient>
    <radialGradient id="vcx3-knob-face" cx="0.38" cy="0.3" r="0.8">
      <stop offset="0" style="stop-color: var(--button)" />
      <stop offset="0.6" style="stop-color: var(--knob)" />
      <stop offset="1" style="stop-color: var(--knob)" />
    </radialGradient>
  </defs>

  <rect class="panel" x={CHEEK_W} y={PANEL_TOP} width={CANVAS_W - 2 * CHEEK_W} height={CANVAS_H - PANEL_TOP} />
  <line class="panel-edge" x1={CHEEK_W} y1={PANEL_TOP + 0.5} x2={CANVAS_W - CHEEK_W} y2={PANEL_TOP + 0.5} />
  {#each rules as x (x)}
    <line class="rule" x1={x} y1={BOXES.master.y + 8} x2={x} y2={BOXES.master.y + BOXES.master.h - 8} />
  {/each}

  <g>
    <rect class="wood" x="0" y="0" width={CHEEK_W} height={CANVAS_H} rx="3" />
    {#each left as d (d)}<path class="grain" {d} />{/each}
    <rect class="wood-edge" x={CHEEK_W - 1.5} y="0" width="1.5" height={CANVAS_H} />
  </g>
  <g>
    <rect class="wood" x={CANVAS_W - CHEEK_W} y="0" width={CHEEK_W} height={CANVAS_H} rx="3" />
    {#each right as d (d)}<path class="grain" {d} />{/each}
    <rect class="wood-edge" x={CANVAS_W - CHEEK_W} y="0" width="1.5" height={CANVAS_H} />
  </g>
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
  .panel-edge {
    stroke: var(--legend);
    stroke-opacity: 0.12;
    stroke-width: 1;
  }
  .rule {
    stroke: var(--legend);
    stroke-opacity: 0.1;
    stroke-width: 1;
  }
  .wood {
    fill: var(--wood);
  }
  .grain {
    fill: none;
    stroke: #000;
    stroke-opacity: 0.28;
    stroke-width: 0.8;
  }
  .wood-edge {
    fill: #000;
    fill-opacity: 0.35;
  }
</style>
