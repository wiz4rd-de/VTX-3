<script lang="ts">
  // The front panel (§5.2): upper plate then lower plate, sections left to right. DOM order is Tab order (R-U3).
  import { STEP_Y, panelRight, panelSections, type GroupLegend, type SectionId } from '../layout';
  import { useApp } from '../ctx';
  import { paramInfo } from '../model';
  import Knob from './Knob.svelte';
  import Drawbar from './Drawbar.svelte';
  import PanelButton from './PanelButton.svelte';

  const { store } = useApp();
  const sections = $derived(panelSections(store.mode));
  const SECTION_NAMES: Record<SectionId, string> = {
    tone: 'Tone',
    upper: 'Upper drawbars',
    lower: 'Lower drawbars',
    master: 'Master',
    percussion: 'Percussion',
    upperSelector: 'Upper preset',
    lowerSelector: 'Lower preset',
    rotary: 'Rotary',
  };

  /** Two half brackets that leave a gap for the text (about 7.6 px per character). */
  function bracketPath(l: GroupLegend): string {
    if (!l.bracket) return '';
    const w = l.bracket.x2 - l.bracket.x1;
    const mid = l.cx - l.bracket.x1;
    const gap = l.text.length * 4.3 + 6;
    return `M1 0 V8.5 H${mid - gap} M${w + 1} 0 V8.5 H${mid + gap}`;
  }
</script>

{#each sections as s (s.id + store.mode)}
  <div class="section" role="group" aria-label={SECTION_NAMES[s.id]} data-testid={`section-${s.id}`}>
    {#each s.legends as l (l.text)}
      {#if l.bracket}
        <svg
          class="bracket"
          style:left={`${l.bracket.x1 - 1}px`}
          style:top={`${l.y - 2}px`}
          width={l.bracket.x2 - l.bracket.x1 + 2}
          height="10"
          aria-hidden="true"
        >
          <path d={bracketPath(l)} />
        </svg>
      {/if}
      <div class="group" style:left={`${l.cx - 80}px`} style:top={`${l.y}px`} aria-hidden="true">{l.text}</div>
    {/each}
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
  </div>
{/each}
<div
  class="wordmark"
  data-testid="wordmark"
  style:left={`${panelRight(store.mode) - 64}px`}
  style:top={`${STEP_Y - 32}px`}
>
  VTX-3
</div>

<style>
  .section {
    display: block;
  }
  .group {
    position: absolute;
    width: 160px;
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
  .bracket {
    position: absolute;
    pointer-events: none;
  }
  .bracket path {
    fill: none;
    stroke: var(--legend);
    stroke-width: 1;
  }
  /* nameplate in the lower right corner of the upper plate */
  .wordmark {
    position: absolute;
    width: 60px;
    text-align: center;
    font-family: 'Oswald', sans-serif;
    font-weight: 500;
    font-size: 17px;
    line-height: 22px;
    letter-spacing: 0.1em;
    text-indent: 0.1em;
    color: var(--cap-ivory);
    pointer-events: none;
    user-select: none;
  }
</style>
