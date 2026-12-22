<script lang="ts">
  // Full-screen problem message (§5.6): replaces the UI and names the problem and how to fix it.
  let { message }: { message: string } = $props();
</script>

<div class="problem" role="alert" data-testid="problem">
  <p>{message}</p>
</div>

<style>
  .problem {
    position: fixed;
    inset: 0;
    display: flex;
    align-items: center;
    justify-content: center;
    padding: 24px;
    box-sizing: border-box;
    background: var(--body);
    color: var(--legend);
  }
  p {
    max-width: 680px;
    margin: 0;
    font-size: 20px;
    font-weight: 500;
    line-height: 1.4;
    text-align: center;
  }
</style>
