<script lang="ts">
  // Settings (§5.5). Every change applies immediately; values shown are the core's.
  import Overlay from '../overlay/Overlay.svelte';
  import Choice from './Choice.svelte';
  import { useApp } from '../ctx';
  import { KEY, LOWER_CHANNELS, UPPER_CHANNELS, ZOOM_VALUES } from '../model';
  import { middleEllipsis } from '../text';

  const { store, ui, actions } = useApp();

  function zoomLabel(z: number): string {
    return z === 0 ? 'Fit' : `${z} %`;
  }

  function toggleOnEnter(e: KeyboardEvent) {
    // With keyboard play on, Space is the footswitch, so Enter activates checkboxes (R-K2).
    if (e.key === 'Enter') {
      e.preventDefault();
      (e.currentTarget as HTMLInputElement).click();
    }
  }
</script>

<Overlay title="Settings" testid="settings">
  <div class="cols">
    <div class="col left">
      <Choice
        label="Mode"
        testid="settings-mode"
        options={[
          { value: 0, label: 'Single', testid: 'settings-mode-single' },
          { value: 1, label: 'Dual', testid: 'settings-mode-dual' },
        ]}
        value={store.values[KEY.mode]}
        onchange={(v) => actions.setParam(KEY.mode, v)}
      />
      <Choice
        label="Rotary output"
        testid="settings-rotary-output"
        options={[
          { value: 0, label: 'Mono', testid: 'settings-rotary-mono' },
          { value: 1, label: 'Stereo', testid: 'settings-rotary-stereo' },
        ]}
        value={store.values[KEY.rotaryOutput]}
        onchange={(v) => actions.setParam(KEY.rotaryOutput, v)}
      />
      <Choice
        label="Top filters 5⅓′ and 2⅔′"
        testid="settings-top-filters"
        options={[
          { value: 0, label: 'Original', testid: 'settings-top-original' },
          { value: 1, label: 'Gentle', testid: 'settings-top-gentle' },
        ]}
        value={store.values[KEY.topFilters]}
        onchange={(v) => actions.setParam(KEY.topFilters, v)}
      />
      <Choice
        label="Computer keyboard play"
        testid="settings-keyboard-play"
        options={[
          { value: 1, label: 'On', testid: 'settings-keyboard-on' },
          { value: 0, label: 'Off', testid: 'settings-keyboard-off' },
        ]}
        value={store.values[KEY.keyboardPlay]}
        onchange={(v) => actions.setParam(KEY.keyboardPlay, v)}
      />
      <div class="row">
        <label for="settings-zoom">Zoom</label>
        <select
          tabindex="0"
          id="settings-zoom"
          data-testid="settings-zoom"
          value={store.values[KEY.zoom]}
          onchange={(e) => actions.setParam(KEY.zoom, Number(e.currentTarget.value))}
        >
          {#each ZOOM_VALUES as z (z)}<option value={z}>{zoomLabel(z)}</option>{/each}
        </select>
      </div>
      <div class="row">
        <label for="settings-upper-channel">Upper receive channel</label>
        <select
          tabindex="0"
          id="settings-upper-channel"
          data-testid="settings-upper-channel"
          value={store.values[KEY.upperChannel]}
          onchange={(e) => actions.setParam(KEY.upperChannel, Number(e.currentTarget.value))}
        >
          {#each UPPER_CHANNELS as ch (ch)}<option value={ch}>{ch === 0 ? 'ALL' : ch}</option>{/each}
        </select>
      </div>
      {#if store.mode === 'dual'}
        <div class="row">
          <label for="settings-lower-channel">Lower receive channel</label>
          <select
            tabindex="0"
            id="settings-lower-channel"
            data-testid="settings-lower-channel"
            value={store.values[KEY.lowerChannel]}
            onchange={(e) => actions.setParam(KEY.lowerChannel, Number(e.currentTarget.value))}
          >
            {#each LOWER_CHANNELS as ch (ch)}<option value={ch}>{ch}</option>{/each}
          </select>
        </div>
      {/if}
    </div>

    {#if store.build !== 'plugin'}
      <div class="col right" data-testid="settings-devices">
        {#if store.build === 'standalone'}
          <button type="button" tabindex="0" class="ob" data-testid="settings-devices-button" onclick={() => actions.openDeviceSelector()}>
            Audio/MIDI devices…
          </button>
        {:else}
          <h3 id="settings-midi-label">MIDI inputs</h3>
          {#if store.midiAvailable === false}
            <p class="dim" data-testid="settings-midi-unavailable">MIDI not available — use the computer keyboard.</p>
          {:else if store.midiAvailable === true}
            <ul class="inputs" aria-labelledby="settings-midi-label" data-testid="settings-midi-inputs">
              {#each store.midiInputs as input (input.id)}
                <li>
                  <label title={input.name}>
                    <input
                      type="checkbox"
                      tabindex="0"
                      checked={input.enabled}
                      aria-label={input.name}
                      data-testid={`settings-midi-input-${input.id}`}
                      onchange={(e) => actions.setMidiInput(input.id, e.currentTarget.checked)}
                      onkeydown={toggleOnEnter}
                    />
                    <span class="iname">{middleEllipsis(input.name, 40)}</span>
                  </label>
                </li>
              {/each}
            </ul>
          {/if}
        {/if}
      </div>
    {/if}
  </div>

  <div class="foot">
    <div class="status" role="status" data-testid="settings-status">
      {store.saveError ?? ''}
    </div>
    <button type="button" tabindex="0" class="ob" data-testid="settings-service" onclick={() => ui.open('service', store.slot)}>Service…</button>
    <button type="button" tabindex="0" class="ob" data-testid="settings-close" onclick={() => ui.close()}>Close</button>
  </div>
</Overlay>

<style>
  .cols {
    display: flex;
    gap: 30px;
    flex: 1;
    min-height: 0;
  }
  .col {
    display: flex;
    flex-direction: column;
    gap: 4px;
  }
  .left {
    flex: 0 1 440px;
  }
  .right {
    flex: 1;
    min-width: 0;
    align-items: flex-start;
  }
  .row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    height: 36px;
  }
  select {
    width: 168px;
  }
  h3 {
    margin: 6px 0 10px;
    font-size: 14px;
    font-weight: 600;
    letter-spacing: 0.08em;
    text-transform: uppercase;
  }
  p {
    margin: 0;
  }
  .inputs {
    list-style: none;
    margin: 0;
    padding: 0;
    max-height: 230px;
    overflow-y: auto;
    width: 100%;
  }
  .inputs li {
    height: 28px;
    display: flex;
    align-items: center;
  }
  .inputs label {
    display: flex;
    align-items: center;
    gap: 8px;
    white-space: nowrap;
    cursor: pointer;
  }
  .inputs input {
    width: 16px;
    height: 16px;
    margin: 0;
    accent-color: var(--legend);
  }
  .foot {
    display: flex;
    align-items: center;
    gap: 10px;
    margin-top: 10px;
  }
  .status {
    flex: 1;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
</style>
