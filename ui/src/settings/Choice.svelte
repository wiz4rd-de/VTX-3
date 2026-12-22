<script lang="ts" generics="T">
  // A two-button choice (Settings: Mode, Rotary output, Top filters, Computer keyboard play).
  let {
    label,
    testid,
    options,
    value,
    onchange,
  }: {
    label: string;
    testid: string;
    options: { value: T; label: string; testid: string }[];
    value: T;
    onchange: (v: T) => void;
  } = $props();
</script>

<div class="row">
  <span class="label" id={`${testid}-label`}>{label}</span>
  <div class="choice" role="radiogroup" aria-labelledby={`${testid}-label`} data-testid={testid}>
    {#each options as o (o.testid)}
      <button
        type="button"
        tabindex="0"
        class="ob"
        role="radio"
        aria-checked={o.value === value}
        data-testid={o.testid}
        onclick={() => {
          if (o.value !== value) onchange(o.value);
        }}>{o.label}</button
      >
    {/each}
  </div>
</div>

<style>
  .row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    height: 36px;
  }
  .choice {
    display: flex;
  }
  .choice :global(button) {
    width: 84px;
    padding: 0 8px;
    border-radius: 0 !important;
  }
  .choice :global(button:first-child) {
    border-radius: 3px 0 0 3px !important;
  }
  .choice :global(button:last-child) {
    border-radius: 0 3px 3px 0 !important;
    border-left: none !important;
  }
</style>
