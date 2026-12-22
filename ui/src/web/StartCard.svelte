<script lang="ts">
  // Web start card (§5.6). Covers the whole window; the click or key that dismisses it is swallowed and reaches no
  // control and not the computer keyboard. Esc does not dismiss it: browsers do not count Esc as a user gesture, so
  // audio could not start from it.
  import { onMount } from 'svelte';

  let { onstart }: { onstart: () => void } = $props();
  let done = false;

  function dismiss() {
    if (done) return;
    done = true;
    onstart();
  }

  onMount(() => {
    const swallowed = new Set<string>();
    const down = (e: KeyboardEvent) => {
      if (done) return;
      e.preventDefault();
      e.stopImmediatePropagation();
      if (e.key === 'Escape' || e.repeat) return;
      swallowed.add(e.code);
      dismiss();
    };
    // The dismissing key's keyup usually arrives after the card is gone; it is swallowed too.
    const up = (e: KeyboardEvent) => {
      if (swallowed.delete(e.code)) {
        e.preventDefault();
        e.stopImmediatePropagation();
      }
      if (done && swallowed.size === 0) window.removeEventListener('keyup', up, true);
    };
    window.addEventListener('keydown', down, true);
    window.addEventListener('keyup', up, true);
    return () => {
      window.removeEventListener('keydown', down, true);
      if (swallowed.size === 0) window.removeEventListener('keyup', up, true);
    };
  });
</script>

<div
  class="cover"
  data-testid="start-card"
  role="presentation"
  onpointerdown={(e) => {
    e.preventDefault();
    e.stopPropagation();
  }}
  onpointerup={(e) => e.stopPropagation()}
  onclick={(e) => {
    e.preventDefault();
    e.stopPropagation();
    dismiss();
  }}
  ondblclick={(e) => e.stopPropagation()}
  oncontextmenu={(e) => e.preventDefault()}
>
  <div class="card">Click or press any key to start VTX-3</div>
</div>

<style>
  .cover {
    position: fixed;
    inset: 0;
    z-index: 100;
    display: flex;
    align-items: center;
    justify-content: center;
    cursor: pointer;
  }
  .card {
    padding: 22px 38px;
    border: 1px solid rgb(236 233 225 / 0.2);
    border-radius: 6px;
    background: var(--overlay);
    color: var(--legend);
    font-size: 22px;
    font-weight: 600;
    letter-spacing: 0.04em;
    box-shadow: 0 18px 60px rgb(0 0 0 / 0.7);
  }
</style>
