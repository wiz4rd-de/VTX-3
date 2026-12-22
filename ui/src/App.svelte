<script lang="ts">
  // Root: uniform scale-to-fit of the canvas (852 or 1400 × 480 by mode) with letterbox (§5.1), overlays over a dimmed panel,
  // computer keyboard and shortcuts (R-K1, R-K2, R-U2), file drop (F-5) and the web start card (§5.6).
  import { onMount } from 'svelte';
  import type { AppContext } from './ctx';
  import { provideApp } from './ctx';
  import { CANVAS_H, canvasW, fitScale } from './layout';
  import { KEY } from './model';
  import { ComputerKeyboard, attachKeyboard, isTextField, type Shortcut } from './keyboard';
  import PanelArt from './panel/PanelArt.svelte';
  import Panel from './panel/Panel.svelte';
  import RegistrationBar from './panel/RegistrationBar.svelte';
  import Tooltip from './panel/Tooltip.svelte';
  import Manager from './manager/Manager.svelte';
  import Settings from './settings/Settings.svelte';
  import Service from './settings/Service.svelte';
  import StartCard from './web/StartCard.svelte';

  let { ctx, web }: { ctx: AppContext; web: boolean } = $props();
  // svelte-ignore state_referenced_locally
  provideApp(ctx);
  // svelte-ignore state_referenced_locally
  const { store, ui, actions } = ctx;

  const width = $derived(canvasW(store.mode));
  // svelte-ignore state_referenced_locally
  let vw = $state(canvasW(store.mode));
  let vh = $state(CANVAS_H);
  const scale = $derived(fitScale(vw, vh, store.build, store.zoom, store.mode));
  $effect(() => {
    ui.scale = scale;
  });

  /** Panel input is live once the snapshot is in and, on the web, after the first gesture. */
  const live = () => store.connected && store.lit;

  function shortcut(s: Shortcut) {
    if (!live()) return;
    switch (s) {
      case 'manager':
        ui.open('manager', store.slot);
        break;
      case 'settings':
        ui.open('settings', store.slot);
        break;
      case 'store':
        actions.store();
        break;
      case 'prev':
        actions.prevSlot();
        break;
      case 'next':
        actions.nextSlot();
        break;
      case 'close':
        ui.close();
        break;
    }
  }

  const keyboard = new ComputerKeyboard({
    noteOn: (n) => actions.noteOn(n),
    noteOff: (n) => actions.noteOff(n),
    releaseKeys: () => actions.releaseKeys(),
    footswitch: () => actions.footswitch(),
    setPlay: (on) => {
      if (live()) actions.setParam(KEY.keyboardPlay, on ? 1 : 0);
    },
    shortcut,
    isPlayOn: () => live() && store.keyboardPlay,
    isTextFieldFocused: () => isTextField(document.activeElement),
    isOverlayOpen: () => ui.overlay !== null,
  });

  $effect(() => {
    if (!store.keyboardPlay) keyboard.releaseAll(); // toggling play off releases all keys (R-K2)
  });

  function hasFiles(e: DragEvent): boolean {
    return [...(e.dataTransfer?.types ?? [])].includes('Files');
  }

  onMount(() => {
    const detach = attachKeyboard(keyboard, { win: window, doc: document });
    const over = (e: DragEvent) => {
      if (!hasFiles(e)) return;
      e.preventDefault();
      if (e.dataTransfer) e.dataTransfer.dropEffect = live() ? 'copy' : 'none';
    };
    const drop = (e: DragEvent) => {
      if (!hasFiles(e)) return;
      e.preventDefault();
      if (!live()) return; // files dropped before the gesture are ignored (§5.6)
      const file = e.dataTransfer?.files[0]; // only the first file of a drop (F-5)
      if (!file) return;
      ui.open('manager', store.slot);
      actions.dropFile(file);
    };
    window.addEventListener('dragover', over);
    window.addEventListener('drop', drop);
    return () => {
      keyboard.releaseAll();
      detach();
      window.removeEventListener('dragover', over);
      window.removeEventListener('drop', drop);
    };
  });
</script>

<main aria-label="VTX-3">
<div class="viewport" bind:clientWidth={vw} bind:clientHeight={vh} data-testid="viewport">
  <div class="stage" style:width={`${width * scale}px`} style:height={`${CANVAS_H * scale}px`}>
    <div class="canvas" style:width={`${width}px`} style:transform={`scale(${scale})`} data-testid="canvas" data-scale={scale}>
      <PanelArt />
      {#if store.connected}
        <RegistrationBar />
        <Panel />
        <Tooltip />
      {/if}
    </div>
    {#if ui.overlay !== null && store.connected}
      <div class="backdrop" data-testid="overlay-backdrop" role="presentation" onclick={() => ui.close()}></div>
      <div class="layer" style:width={`${width}px`} style:transform={`scale(${scale})`}>
        {#if ui.overlay === 'manager'}
          <Manager />
        {:else if ui.overlay === 'settings'}
          <Settings />
        {:else}
          <Service />
        {/if}
      </div>
    {/if}
  </div>
</div>
{#if web && !store.started}
  <StartCard onstart={() => actions.start()} />
{/if}
</main>

<style>
  .viewport {
    position: fixed;
    inset: 0;
    overflow: auto;
    display: flex;
    background: var(--body);
  }
  .stage {
    position: relative;
    flex: none;
    margin: auto;
  }
  .canvas,
  .layer {
    position: absolute;
    left: 0;
    top: 0;
    height: 480px;
    transform-origin: 0 0;
    user-select: none;
    -webkit-user-select: none;
  }
  .canvas {
    background: var(--body);
    overflow: hidden;
  }
  .layer {
    z-index: 11;
    pointer-events: none;
  }
  .backdrop {
    position: fixed;
    inset: 0;
    z-index: 10;
    background: rgb(0 0 0 / 0.55);
  }
</style>
