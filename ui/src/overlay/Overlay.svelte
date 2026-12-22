<script lang="ts">
  // The overlay frame (§5.1: 900 × 420, in Single 820 × 420), centred on the canvas. Focus moves into it on open, is trapped inside
  // (R-U3) and returns to where it was on close.
  import type { Snippet } from 'svelte';
  import { onMount } from 'svelte';
  import { useApp } from '../ctx';
  import { CANVAS_H, OVERLAY_H, canvasW, overlayW } from '../layout';
  import { FOCUSABLE_SELECTOR, trapIndex } from '../tabOrder';

  let {
    title,
    testid,
    children,
    initialFocus,
  }: { title: string; testid: string; children: Snippet; initialFocus?: string } = $props();

  const { store } = useApp();
  let dialog: HTMLDivElement;

  function focusables(): HTMLElement[] {
    return [...dialog.querySelectorAll<HTMLElement>(FOCUSABLE_SELECTOR)].filter(
      (el) => !el.hasAttribute('disabled') && el.getClientRects().length > 0,
    );
  }

  function keydown(e: KeyboardEvent) {
    if (e.key !== 'Tab' || e.altKey || e.ctrlKey || e.metaKey) return;
    // The overlay moves focus itself, in reading (DOM) order, wrapping at the ends; this also keeps it inside when
    // the engine's own Tab order would skip controls (WebKit without "Tab highlights each item").
    const items = focusables();
    const cur = items.indexOf(document.activeElement as HTMLElement);
    e.preventDefault();
    items[trapIndex(items.length, cur, e.shiftKey)]?.focus();
  }

  onMount(() => {
    const previous = document.activeElement as HTMLElement | null;
    const first = (initialFocus ? dialog.querySelector<HTMLElement>(initialFocus) : null) ?? focusables()[0];
    first?.focus();
    const out = (e: FocusEvent) => {
      // Focus that escapes (e.g. a click on the letterbox) is pulled back into the overlay.
      if (e.relatedTarget instanceof Node && !dialog.contains(e.relatedTarget)) focusables()[0]?.focus();
    };
    dialog.addEventListener('focusout', out);
    return () => {
      dialog.removeEventListener('focusout', out);
      if (previous && previous.isConnected) previous.focus({ preventScroll: true });
    };
  });
</script>

<div
  bind:this={dialog}
  class="overlay"
  role="dialog"
  aria-modal="true"
  aria-label={title}
  tabindex="-1"
  data-testid={testid}
  style:left={`${(canvasW(store.mode) - overlayW(store.mode)) / 2}px`}
  style:top={`${(CANVAS_H - OVERLAY_H) / 2}px`}
  style:width={`${overlayW(store.mode)}px`}
  style:height={`${OVERLAY_H}px`}
  onkeydown={keydown}
>
  <h2 class="title">{title}</h2>
  {@render children()}
</div>

<style>
  .overlay {
    position: absolute;
    box-sizing: border-box;
    padding: 16px 22px 18px;
    border: 1px solid rgb(236 233 225 / 0.16);
    border-radius: 6px;
    background: var(--overlay);
    color: var(--legend);
    box-shadow: 0 18px 60px rgb(0 0 0 / 0.7);
    pointer-events: auto;
    outline: none;
    display: flex;
    flex-direction: column;
    font-size: 14px;
  }
  .title {
    margin: 0 0 12px;
    font-size: 18px;
    font-weight: 600;
    letter-spacing: 0.12em;
    text-transform: uppercase;
  }
  .overlay :global(button.ob) {
    height: 30px;
    box-sizing: border-box;
    padding: 0 14px;
    border: 1px solid rgb(236 233 225 / 0.22);
    border-radius: 3px;
    background: rgb(236 233 225 / 0.06);
    color: var(--legend);
    font: inherit;
    font-size: 14px;
    font-weight: 600;
    letter-spacing: 0.04em;
    cursor: pointer;
    outline: none;
    white-space: nowrap;
  }
  .overlay :global(button.ob:hover) {
    background: rgb(236 233 225 / 0.13);
  }
  .overlay :global(button.ob[aria-pressed='true']),
  .overlay :global(button.ob[aria-checked='true']) {
    background: var(--legend);
    color: var(--overlay);
  }
  .overlay :global(:focus-visible) {
    outline: 2px solid var(--legend);
    outline-offset: 2px;
  }
  .overlay :global(select),
  .overlay :global(input[type='text']) {
    height: 30px;
    box-sizing: border-box;
    padding: 0 8px;
    border: 1px solid rgb(236 233 225 / 0.25);
    border-radius: 3px;
    background: var(--tooltip);
    color: var(--legend);
    font: inherit;
    font-size: 14px;
    font-variant-numeric: tabular-nums;
    outline: none;
  }
  .overlay :global(select option) {
    background: var(--overlay);
    color: var(--legend);
  }
  .overlay :global(.dim) {
    color: var(--legend-dim);
  }
</style>
