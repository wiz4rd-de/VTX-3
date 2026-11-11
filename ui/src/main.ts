import './theme.css';
import './fonts/fonts.css';
import './app.css';
import { mountUi } from './app';
import { JuceTransport } from './bridge';
import { JUCE_EVENT_TO_NATIVE, JUCE_EVENT_TO_UI } from './protocol';
import { WEB_ENGINE_MODULE, startWeb, type WebEngine } from './web/host';

const target = document.getElementById('app')!;
const juce = window.__JUCE__;

if (juce) {
  // Standalone or plugin editor: JUCE WebBrowserComponent native integration. The snapshot names the build.
  mountUi(target, { platform: 'desktop', transport: new JuceTransport(juce.backend, JUCE_EVENT_TO_NATIVE, JUCE_EVENT_TO_UI) });
} else {
  // Web: the page's engine module (WASM core in an AudioWorklet, Web MIDI, IndexedDB) is served next to
  // index.html; it supplies the worklet's MessagePort and the page services.
  void startWeb(target, async () => {
    const mod = (await import(/* @vite-ignore */ new URL(WEB_ENGINE_MODULE, document.baseURI).href)) as {
      loadEngine(): Promise<WebEngine>;
    };
    return mod.loadEngine();
  });
}
