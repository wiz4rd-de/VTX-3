<script lang="ts">
  // Service (§5.5, F-8): the six trims of §4.4, Reset per trim, Reset all, Back (to Settings), Close.
  import Overlay from '../overlay/Overlay.svelte';
  import TrimField from './TrimField.svelte';
  import { useApp } from '../ctx';
  import { TRIMS } from '../model';

  const { store, ui, actions } = useApp();
</script>

<Overlay title="Service" testid="service">
  <div class="trims">
    {#each TRIMS as t (t.id)}
      <TrimField {t} />
    {/each}
  </div>
  <div class="foot">
    <button type="button" tabindex="0" class="ob" data-testid="service-reset-all" onclick={() => actions.resetAllTrims()}>Reset all</button>
    <div class="spacer"></div>
    <button type="button" tabindex="0" class="ob" data-testid="service-back" onclick={() => ui.open('settings', store.slot)}>Back</button>
    <button type="button" tabindex="0" class="ob" data-testid="service-close" onclick={() => ui.close()}>Close</button>
  </div>
</Overlay>

<style>
  .trims {
    display: flex;
    flex-direction: column;
    gap: 4px;
    flex: 1;
  }
  .foot {
    display: flex;
    gap: 10px;
    align-items: center;
  }
  .spacer {
    flex: 1;
  }
</style>
