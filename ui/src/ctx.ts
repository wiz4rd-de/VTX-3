import { getContext, setContext } from 'svelte';
import type { UiActions } from './actions';
import type { InFlight } from './inflight';
import type { Store } from './store.svelte';
import type { UiState } from './ui.svelte';

export interface AppContext {
  store: Store;
  ui: UiState;
  actions: UiActions;
  inflight: InFlight;
}

const KEY = Symbol('vtx3-app');

export function provideApp(ctx: AppContext): void {
  setContext(KEY, ctx);
}

export function useApp(): AppContext {
  const ctx = getContext<AppContext | undefined>(KEY);
  if (!ctx) throw new Error('VTX-3 app context missing');
  return ctx;
}

/** Attachment: a non-passive wheel listener, so the handler can call preventDefault (R-U1). */
export function nonPassiveWheel(handler: (e: WheelEvent) => void) {
  return (node: HTMLElement) => {
    node.addEventListener('wheel', handler, { passive: false });
    return () => node.removeEventListener('wheel', handler);
  };
}
