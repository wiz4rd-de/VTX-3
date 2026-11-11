// Dev/screenshot harness: the real UI bundle sources mounted against the test-only fake core. Query parameters:
//   build=standalone|plugin|web   mode=single|dual   demo=1 (named bank, varied registration)   edited=1
//   midi=none|list|denied (web)   status=<kind>      notice=<text>
import '../../src/theme.css';
import '../../src/fonts/fonts.css';
import '../../src/app.css';
import { mountUi } from '../../src/app';
import type { WebServices } from '../../src/bridge';
import type { Build } from '../../src/model';
import type { MidiInput } from '../../src/store.svelte';
import { FakeCore } from '../fake/core';

const q = new URLSearchParams(location.search);
const build = (q.get('build') ?? 'standalone') as Build;
const core = new FakeCore({ platform: build, sync: false });

if (q.get('demo') === '1') {
  const names = ['JAZZ', 'GOSPEL', 'ROCK', 'BALLAD', 'PERC', 'FULL', 'FLUTES', 'REGGAE'];
  names.forEach((n, i) => (core.bank[i + 1].name = n));
  core.bank[2].reg = {
    ...core.bank[2].reg,
    u_16: 8, u_513: 8, u_8: 8, u_4: 6, u_223: 0, u_2: 4, u_135: 0, u_113: 2, u_1: 8,
    l_16: 0, l_513: 0, l_8: 8, l_4: 7, l_223: 4, l_2: 0, l_135: 0, l_113: 0, l_1: 0,
    perc_4: 1, perc_vol: 110, perc_decay: 52, click: 30, overdrive: 38, bass: 74, treble: 58, rot_on: 1, rot_fast: 1,
  };
  core.selectSlot(3);
  core.values.g_volume = 104;
  core.values.g_tune = 64;
}
if (q.get('mode') === 'dual') core.values.mode = 1;
if (q.get('edited') === '1') core.edited = true;
const statusKind = q.get('status');
if (statusKind === 'could_not_save_state') core.status.push({ kind: statusKind, s: 'Could not save state: Permission denied' });
if (statusKind === 'not_saved_in_browser') core.status.push({ kind: statusKind, s: 'Changes will not be saved in this browser.' });
if (q.get('notice')) core.pendingNotice = q.get('notice');

function fakeWeb(): WebServices {
  const midi = q.get('midi') ?? 'list';
  let inputs: MidiInput[] = [
    { id: 'in-1', name: 'USB MIDI Keyboard', enabled: true },
    { id: 'in-2', name: 'IAC Driver Bus 1', enabled: false },
    { id: 'in-3', name: 'A very long MIDI interface name from a vendor that likes long names (port 2)', enabled: true },
  ];
  const subs = new Set<(a: boolean, i: MidiInput[]) => void>();
  const available = () => midi !== 'denied';
  return {
    start() {},
    onMidi(fn) {
      subs.add(fn);
      if (midi !== 'none') fn(available(), available() ? inputs : []);
      return () => subs.delete(fn);
    },
    setMidiInput(id, enabled) {
      inputs = inputs.map((i) => (i.id === id ? { ...i, enabled } : i));
      for (const fn of subs) fn(available(), inputs);
    },
  };
}

const mounted = mountUi(document.getElementById('app')!, {
  platform: build === 'web' ? 'web' : 'desktop',
  transport: core.transport(),
  web: build === 'web' ? fakeWeb() : undefined,
});

(window as unknown as { __harness: unknown }).__harness = { core, store: mounted.store };
