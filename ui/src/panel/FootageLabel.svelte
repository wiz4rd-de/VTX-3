<script lang="ts">
  // Prints a footage such as 5⅓′ with a composed fraction (the bundled latin font subsets carry no vulgar fractions).
  let { whole, frac, prime = true }: { whole: string; frac: [string, string] | null; prime?: boolean } = $props();
</script>

<span class="fl">{whole}{#if frac}<span class="frac"><sup>{frac[0]}</sup>⁄<sub>{frac[1]}</sub></span>{/if}{#if prime}<span class="prime">′</span>{/if}</span>

<style>
  .fl {
    white-space: nowrap;
  }
  .frac {
    font-size: 0.62em;
    margin-left: 0.05em;
    letter-spacing: 0;
  }
  sup,
  sub {
    font-size: 1em;
    line-height: 0;
    position: relative;
    vertical-align: baseline;
  }
  sup {
    top: -0.55em;
  }
  sub {
    top: 0.15em;
  }
  .prime {
    margin-left: 0.04em;
  }
</style>
