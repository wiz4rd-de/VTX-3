// Mounting the UI. The same bundle serves the standalone, the plugin editor and the web page; only the transport
// (and, on the web, the page services) differ.

import { mount, unmount } from 'svelte';
import App from './App.svelte';
import Problem from './web/Problem.svelte';
import { Bridge, type Platform, type Transport, type WebServices } from './bridge';
import { InFlight } from './inflight';
import { PARAM_IDS } from './model';
import { Store } from './store.svelte';
import { UiState } from './ui.svelte';

export interface MountOptions {
  platform: Platform;
  transport: Transport;
  /** Web only. */
  web?: WebServices;
}

export interface MountedUi {
  bridge: Bridge;
  store: Store;
  unmount(): void;
}

export function mountUi(target: HTMLElement, o: MountOptions): MountedUi {
  const store = new Store();
  // Until the snapshot names the build, only web vs desktop is known (it decides the start card).
  store.build = o.platform === 'web' ? 'web' : 'standalone';
  const ui = new UiState();
  const bridge = new Bridge(store, o.transport, o.platform, o.web);
  const inflight = new InFlight(store, PARAM_IDS);
  const app = mount(App, { target, props: { ctx: { store, ui, actions: bridge, inflight }, web: o.platform === 'web' } });
  bridge.connect();
  return {
    bridge,
    store,
    unmount() {
      bridge.disconnect();
      inflight.dispose();
      void unmount(app);
    },
  };
}

/** Replaces the UI with a full-screen problem message (§5.6). */
export function mountProblem(target: HTMLElement, message: string): void {
  target.replaceChildren();
  mount(Problem, { target, props: { message } });
}
