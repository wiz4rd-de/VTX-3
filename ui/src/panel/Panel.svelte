<script lang="ts">
  // The front panel (§5.2): sections left to right, controls in table order. DOM order is Tab order (R-U3).
  import { BOXES, panelSections, type SectionId } from '../layout';
  import { useApp } from '../ctx';
  import { paramInfo } from '../model';
  import Knob from './Knob.svelte';
  import Drawbar from './Drawbar.svelte';
  import PanelButton from './PanelButton.svelte';

  const { store } = useApp();
  const sections = $derived(panelSections(store.mode));
  const SECTION_NAMES: Record<SectionId, string> = {
    master: 'Master',
    tone: 'Tone',
    percussion: 'Percussion',
    upper: 'Upper',
    lower: 'Lower',
    rotary: 'Rotary',
  };
</script>

{#each sections as s (s.id + store.mode)}
  <div class="section" role="group" aria-label={SECTION_NAMES[s.id]} data-testid={`section-${s.id}`}>
    {#if s.header}
      <div class="header" style:left={`${s.box.x}px`} style:top={`${s.box.y + 6}px`} style:width={`${s.box.w}px`}>
        {s.header}
      </div>
    {/if}
    {#each s.controls.filter((c) => c.kind !== 'radio') as c (c.key)}
      {#if c.kind === 'knob'}
        <Knob {c} />
      {:else if c.kind === 'drawbar'}
        <Drawbar {c} />
      {:else}
        <PanelButton {c} />
      {/if}
    {/each}
    {#if s.controls.some((c) => c.kind === 'radio')}
      {@const radios = s.controls.filter((c) => c.kind === 'radio')}
      <div role="radiogroup" aria-label={paramInfo(radios[0].param).name}>
        {#each radios as c (c.key)}
          <PanelButton {c} />
        {/each}
      </div>
    {/if}
    {#if s.id === 'lower' && store.mode === 'single'}
      <div
        class="wordmark"
        data-testid="wordmark"
        style:left={`${BOXES.lower.x}px`}
        style:top={`${BOXES.lower.y}px`}
        style:width={`${BOXES.lower.w}px`}
        style:height={`${BOXES.lower.h}px`}
      >
        VTX-3
      </div>
    {/if}
  </div>
{/each}

<style>
  .section {
    display: block;
  }
  .header {
    position: absolute;
    text-align: center;
    font-size: 13px;
    font-weight: 600;
    letter-spacing: 0.22em;
    color: var(--legend);
    pointer-events: none;
  }
  .wordmark {
    position: absolute;
    display: flex;
    align-items: center;
    justify-content: center;
    font-family: 'Oswald', sans-serif;
    font-weight: 500;
    font-size: 76px;
    letter-spacing: 0.12em;
    color: var(--legend);
    pointer-events: none;
    user-select: none;
  }
</style>
