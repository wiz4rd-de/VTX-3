<script lang="ts">
  // Hover tooltip (R-P3): shows the display string the core sent for the hovered control, verbatim. It appears
  // after a short hover delay, at once while a control is dragged, and never changes a value.
  import { useApp } from '../ctx';
  import { canvasW } from '../layout';
  import { tooltipKey } from '../tooltip';
  import { panelSections } from '../layout';

  const { store, ui } = useApp();
  const DELAY_MS = 350;

  let shownKey = $state<string | null>(null);

  $effect(() => {
    const key = ui.hover?.key ?? null;
    if (key === null) {
      shownKey = null;
      return;
    }
    if (ui.dragging === key) {
      shownKey = key;
      return;
    }
    shownKey = null;
    const t = setTimeout(() => (shownKey = key), DELAY_MS);
    return () => clearTimeout(t);
  });

  const controls = $derived(new Map(panelSections(store.mode).flatMap((s) => s.controls.map((c) => [c.key, c] as const))));
  const text = $derived.by(() => {
    if (shownKey === null || !store.connected) return '';
    const c = controls.get(shownKey);
    return c ? (store.displays[tooltipKey(c)] ?? '') : '';
  });
  const align = $derived(ui.hover ? (ui.hover.x < 160 ? 'start' : ui.hover.x > canvasW(store.mode) - 160 ? 'end' : 'middle') : 'middle');
</script>

{#if text && ui.hover && ui.overlay === null}
  <div
    class={['tip', align]}
    role="tooltip"
    data-testid="tooltip"
    style:left={`${ui.hover.x}px`}
    style:top={`${ui.hover.y}px`}
  >
    {text}
  </div>
{/if}

<style>
  .tip {
    position: absolute;
    z-index: 20;
    padding: 3px 8px;
    border: 1px solid rgb(236 233 225 / 0.16);
    border-radius: 3px;
    background: var(--tooltip);
    color: var(--legend);
    font-size: 13px;
    font-weight: 500;
    font-variant-numeric: tabular-nums;
    white-space: nowrap;
    pointer-events: none;
    transform: translate(-50%, -100%);
  }
  .tip.start {
    transform: translate(-30px, -100%);
  }
  .tip.end {
    transform: translate(calc(-100% + 30px), -100%);
  }
</style>
