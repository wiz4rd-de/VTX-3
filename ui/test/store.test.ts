import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { Bridge, JuceTransport, PortTransport, type JuceBackend, type Transport } from '../src/bridge';
import { InFlight } from '../src/inflight';
import { KEY, PARAM_IDS } from '../src/model';
import { decode } from '../src/protocol';
import { NOTICE_MS, Store } from '../src/store.svelte';
import { FakeCore } from './fake/core';

function setup(platform: 'standalone' | 'plugin' | 'web' = 'standalone') {
  const core = new FakeCore({ platform });
  const store = new Store();
  const bridge = new Bridge(store, core.transport(), platform === 'web' ? 'web' : 'desktop');
  return { core, store, bridge };
}

/** A transport that records what the UI sends and lets the test deliver payloads. */
function recorder() {
  const sent: unknown[] = [];
  let deliver: (payload: unknown) => void = () => {};
  const transport: Transport = {
    send: (json) => sent.push(JSON.parse(json)),
    listen: (h) => {
      deliver = h;
      return () => {};
    },
  };
  return { sent, transport, deliver: (p: unknown) => deliver(p) };
}

const SNAPSHOT = {
  t: 'snapshot',
  platform: 'plugin',
  params: {
    g_volume: { value: 100, display: 'Volume 7.9 = -2.1 dB', typed: '7.9' },
    u_sel: { value: 2, display: 'II', typed: '', buttons: ['DRAWBAR: off', 'I: off', 'II: selected', 'III: off'] },
    kbd_play: { value: 0, display: 'off', typed: '' },
  },
  edited: false,
  slot: 3,
  panel_name: 'GOSPEL',
  slots: Array.from({ length: 64 }, (_, i) => (i === 2 ? 'GOSPEL' : 'INIT')),
  status: [],
};

describe('R-S3 snapshot first, then incremental changes', () => {
  it('shows nothing before the snapshot; hello asks for it and it is applied whole', () => {
    const { core, store, bridge } = setup();
    core.values.u_8 = 5;
    core.slot = 7;
    core.name = 'ROCK';
    expect(store.connected).toBe(false);
    bridge.connect();
    expect(core.received[0]).toEqual({ t: 'hello', v: 1 });
    expect(store.connected).toBe(true);
    expect(store.values.u_8).toBe(5);
    expect(store.displays.u_8).toBe("Upper 8' 5 = -9.0 dB");
    expect(store.shown.u_8).toBe('5');
    expect(store.slotLabel).toBe('7 ROCK');
    expect(store.build).toBe('standalone');
  });

  it('decodes the documented snapshot: params object, buttons, names, platform', () => {
    const store = new Store();
    const r = recorder();
    new Bridge(store, r.transport, 'desktop').connect();
    r.deliver(JSON.stringify(SNAPSHOT));
    expect(store.build).toBe('plugin');
    expect(store.values.g_volume).toBe(100);
    expect(store.shown.g_volume).toBe('7.9');
    expect(store.displays['u_sel#2']).toBe('II: selected');
    expect(store.keyboardPlay).toBe(false);
    expect(store.slotLabel).toBe('3 GOSPEL');
    expect(store.names[2]).toBe('GOSPEL');
  });

  it('drops incremental messages that arrive before the snapshot', () => {
    const store = new Store();
    const r = recorder();
    new Bridge(store, r.transport, 'desktop').connect();
    r.deliver('{"t":"param","field":"u_8","value":3,"display":"x","typed":"3"}');
    r.deliver('{"t":"slot","slot":9}');
    expect(store.connected).toBe(false);
    expect(store.values.u_8).toBe(0);
    expect(store.slot).toBe(1);
  });

  it('every later change from the core reaches the store', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.setParam('u_8', 2);
    expect(store.values.u_8).toBe(2);
    expect(store.edited).toBe(true);
    bridge.setParam('u_sel', 2);
    expect(store.displays['u_sel#2']).toBe('II: selected');
    expect(store.displays['u_sel#0']).toBe('DRAWBAR: off');
    bridge.setParam(KEY.mode, 1);
    expect(store.mode).toBe('dual');
  });

  it('a control never writes the store: the value changes only when the core answers', () => {
    const store = new Store();
    const r = recorder();
    const bridge = new Bridge(store, r.transport, 'desktop');
    bridge.connect();
    r.deliver(JSON.stringify(SNAPSHOT));
    bridge.setParam('g_volume', 101);
    expect(store.values.g_volume).toBe(100);
    r.deliver('{"t":"param","field":"g_volume","value":101,"display":"Volume 8.0 = -2.0 dB","typed":"8.0","source":"panel"}');
    expect(store.values.g_volume).toBe(101);
    expect(store.displays.g_volume).toBe('Volume 8.0 = -2.0 dB');
    expect(r.sent).toContainEqual({ t: 'set', field: 'g_volume', value: 101 });
  });

  it('accepts batches and already-parsed objects; malformed messages are dropped, the rest kept in order', () => {
    expect(decode('{"t":"batch","m":[{"t":"slot","slot":4},{"t":"bogus"},{"t":"edited","value":true}]}')).toEqual([
      { t: 'slot', slot: 4 },
      { t: 'edited', value: true },
    ]);
    expect(decode({ t: 'panel_name', name: '' })).toEqual([{ t: 'panel_name', name: '' }]);
    for (const m of [null, 3, 'nope', '{"t":', { t: 'param', field: 'u_8' }, { t: 'param', field: 'u_8', value: 1.5 }, { t: 'zzz' }, []]) {
      expect(decode(m), JSON.stringify(m)).toEqual([]);
    }
  });
});

describe('UI → core messages match docs/ARCHITECTURE.md §12', () => {
  it('every action sends its documented JSON', () => {
    const r = recorder();
    const b = new Bridge(new Store(), r.transport, 'desktop');
    b.connect();
    b.setParam('u_8', 4);
    b.beginGesture('u_8');
    b.endGesture('u_8');
    b.setParamText('click', '12');
    b.resetTrim('trim_am');
    b.resetAllTrims();
    b.selectSlot(5);
    b.prevSlot();
    b.nextSlot();
    b.store();
    b.storeTo(9);
    b.rename(9, 'raw');
    b.copySlot(2, 9);
    b.loadFile();
    b.exportBank();
    b.exportRegistration();
    b.noteOn(60);
    b.noteOff(60);
    b.footswitch();
    b.releaseKeys();
    b.openDeviceSelector();
    b.setMidiInput('in-1', false);
    expect(r.sent).toEqual([
      { t: 'hello', v: 1 },
      { t: 'set', field: 'u_8', value: 4 },
      { t: 'gesture', field: 'u_8', phase: 'begin' },
      { t: 'gesture', field: 'u_8', phase: 'end' },
      { t: 'type', field: 'click', text: '12' },
      { t: 'reset_trim', field: 'trim_am' },
      { t: 'reset_all_trims' },
      { t: 'select_slot', slot: 5 },
      { t: 'prev_slot' },
      { t: 'next_slot' },
      { t: 'store' },
      { t: 'store_here', slot: 9 },
      { t: 'rename', slot: 9, text: 'raw' },
      { t: 'copy_slot', from: 2, to: 9 },
      { t: 'open_file' },
      { t: 'export', what: 'bank' },
      { t: 'export', what: 'registration' },
      { t: 'key', note: 60, on: true },
      { t: 'key', note: 60, on: false },
      { t: 'footswitch' },
      { t: 'release_keys' },
      { t: 'devices' },
      { t: 'midi_enable', id: 'in-1', enabled: false },
    ]);
  });

  it('set values are JSON integers, never fractions', () => {
    const r = recorder();
    const b = new Bridge(new Store(), r.transport, 'desktop');
    b.setParam('g_volume', 64.6);
    b.setParam('g_volume', Number.NaN);
    expect(r.sent).toEqual([{ t: 'set', field: 'g_volume', value: 65 }]);
    expect(JSON.stringify(r.sent[0])).toBe('{"t":"set","field":"g_volume","value":65}');
  });

  it('a param from any source is applied, including "test"', () => {
    const store = new Store();
    const r = recorder();
    new Bridge(store, r.transport, 'desktop').connect();
    r.deliver(JSON.stringify(SNAPSHOT));
    r.deliver('{"t":"param","field":"g_volume","value":90,"display":"Volume 7.1 = -3.0 dB","typed":"7.1","source":"test"}');
    expect(store.values.g_volume).toBe(90);
  });

  it('the speed button tooltip is the core string with the printed SLOW/FAST legend', () => {
    const { store, bridge } = setup();
    bridge.connect();
    expect(store.displays.rot_fast).toBe('SLOW/FAST: SLOW');
    bridge.footswitch();
    expect(store.displays.rot_fast).toBe('SLOW/FAST: FAST');
  });

  it('desktop: JUCE native-integration event "vcx3" with the JSON string as payload, both ways', () => {
    const emitted: [string, unknown][] = [];
    let listener: ((p: unknown) => void) | null = null;
    const backend: JuceBackend = {
      addEventListener: (id, fn) => {
        expect(id).toBe('vcx3');
        listener = fn;
        return [id, 1];
      },
      removeEventListener: () => {},
      emitEvent: (id, payload) => emitted.push([id, payload]),
    };
    const store = new Store();
    new Bridge(store, new JuceTransport(backend), 'desktop').connect();
    expect(emitted).toEqual([['vcx3', '{"t":"hello","v":1}']]);
    listener!(JSON.stringify(SNAPSHOT));
    expect(store.connected).toBe(true);
  });

  it('web: MessagePort postMessage(json) both ways', () => {
    const posted: unknown[] = [];
    const fns: ((e: MessageEvent) => void)[] = [];
    const port = {
      postMessage: (m: unknown) => posted.push(m),
      addEventListener: (_t: 'message', fn: (e: MessageEvent) => void) => fns.push(fn),
      removeEventListener: () => {},
      start: vi.fn(),
    };
    const store = new Store();
    new Bridge(store, new PortTransport(port), 'web').connect();
    expect(port.start).toHaveBeenCalled();
    expect(posted).toEqual(['{"t":"hello","v":1}']);
    fns[0]({ data: JSON.stringify(SNAPSHOT) } as MessageEvent);
    expect(store.slot).toBe(3);
  });
});

describe('notices and status messages (§5.3)', () => {
  beforeEach(() => vi.useFakeTimers());
  afterEach(() => vi.useRealTimers());

  it('a notice shows for 4 s; a new one replaces it and restarts the 4 s', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.store();
    expect(store.notice).toBe('Stored to 1');
    vi.advanceTimersByTime(3000);
    bridge.storeTo(9);
    expect(store.notice).toBe('Stored to 9');
    vi.advanceTimersByTime(NOTICE_MS - 1);
    expect(store.notice).toBe('Stored to 9');
    vi.advanceTimersByTime(1);
    expect(store.notice).toBeNull();
  });

  it('a notice raised while no UI was connected shows for 4 s on connect', () => {
    const { core, store, bridge } = setup();
    core.pendingNotice = 'State was reset.';
    bridge.connect();
    expect(store.notice).toBe('State was reset.');
    vi.advanceTimersByTime(NOTICE_MS);
    expect(store.notice).toBeNull();
  });

  it('status: the complete list replaces the previous one; the first in §5.3 order shows', () => {
    const store = new Store();
    const r = recorder();
    new Bridge(store, r.transport, 'desktop').connect();
    r.deliver(JSON.stringify({ ...SNAPSHOT, status: [{ kind: 'save_failed', text: 'Could not save state: Disk full' }] }));
    expect(store.statusMessage).toBe('Could not save state: Disk full');
    expect(store.saveError).toBe('Could not save state: Disk full');
    r.deliver(
      JSON.stringify({
        t: 'status',
        items: [
          { kind: 'no_audio', text: 'No audio output available.' },
          { kind: 'save_failed', text: 'Could not save state: Disk full' },
        ],
      }),
    );
    expect(store.statusMessage).toBe('No audio output available.');
    r.deliver('{"t":"status","items":[{"kind":"save_failed","text":"Could not save state: Disk full"},{"kind":"not_saved","text":"Changes will not be saved in this browser."}]}');
    expect(store.statusMessage).toBe('Changes will not be saved in this browser.');
    r.deliver('{"t":"status","items":[]}');
    expect(store.statusMessage).toBeNull();
    expect(store.saveError).toBeNull();
  });
});

describe('slots, names, manager and web page messages', () => {
  it('▶ / ◀ wrap and load the slot name; selection is CLEAN', () => {
    const { core, store, bridge } = setup();
    core.bank[63].name = 'LAST';
    bridge.connect();
    bridge.setParam('u_1', 4);
    expect(store.edited).toBe(true);
    bridge.prevSlot();
    expect(store.slotLabel).toBe('64 LAST');
    expect(store.edited).toBe(false);
    bridge.nextSlot();
    expect(store.slot).toBe(1);
  });

  it('an empty name shows the slot number only', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.rename(1, '   ');
    expect(store.name).toBe('');
    expect(store.slotLabel).toBe('1');
  });

  it('rename sends the raw text; the core normalises (AC-F5.1)', () => {
    const { core, store, bridge } = setup();
    bridge.connect();
    bridge.rename(4, 'é😀abcdefghijklm');
    expect(core.received).toContainEqual({ t: 'rename', slot: 4, text: 'é😀abcdefghijklm' });
    expect(store.names[3]).toBe('??abcdefghij');
  });

  it('dropping a row onto itself sends nothing; onto another copies', () => {
    const { core, store, bridge } = setup();
    core.bank[1].name = 'JAZZ';
    bridge.connect();
    bridge.copySlot(2, 2);
    expect(core.received.filter((m) => m.t === 'copy_slot')).toHaveLength(0);
    bridge.copySlot(2, 9);
    expect(store.names[8]).toBe('JAZZ');
  });

  it('a file larger than 1 MiB is sent truncated to 1 MiB + 1 byte so the core rejects it', async () => {
    const r = recorder();
    const bridge = new Bridge(new Store(), r.transport, 'web');
    bridge.dropFile(new File([new Uint8Array(3 * 1024 * 1024)], 'huge.vcx3bank'));
    await vi.waitFor(() => expect(r.sent).toHaveLength(1));
    const msg = r.sent[0] as { t: string; name: string; data: string };
    expect(msg.t).toBe('import');
    expect(msg.name).toBe('huge.vcx3bank');
    expect(atob(msg.data).length).toBe(1024 * 1024 + 1);
  });

  it('a file that cannot be read is reported to the core, which raises "Could not read ‹file name›"', async () => {
    const r = recorder();
    const bridge = new Bridge(new Store(), r.transport, 'web');
    const broken = { name: 'gone.vcx3', slice: () => ({ arrayBuffer: () => Promise.reject(new Error('NotReadableError')) }) };
    bridge.dropFile(broken as unknown as File);
    await vi.waitFor(() => expect(r.sent).toEqual([{ t: 'file_read_error', name: 'gone.vcx3' }]));

    const { store, bridge: b2 } = setup('web');
    b2.connect();
    b2.dropFile(broken as unknown as File);
    await vi.waitFor(() => expect(store.notice).toBe('Could not read gone.vcx3'));
  });

  it('names stay right when the core sends slot_name only for changed names', () => {
    const { core, store, bridge } = setup();
    core.bank[1].name = 'JAZZ';
    bridge.connect();
    const before = core.received.length;
    bridge.copySlot(5, 9); // INIT onto INIT: no slot_name
    bridge.copySlot(2, 9); // JAZZ onto INIT: slot_name
    bridge.copySlot(2, 9); // JAZZ onto JAZZ: none
    expect(core.received.length - before).toBe(3);
    expect(store.names[8]).toBe('JAZZ');
    expect(store.names[4]).toBe('INIT');
  });

  it('midi_inputs from the web page fill the device section, even before the snapshot', () => {
    const store = new Store();
    const r = recorder();
    new Bridge(store, r.transport, 'web').connect();
    r.deliver('{"t":"midi_inputs","available":true,"inputs":[{"id":"a","name":"Keys","enabled":true}]}');
    expect(store.midiAvailable).toBe(true);
    expect(store.midiInputs).toEqual([{ id: 'a', name: 'Keys', enabled: true }]);
    r.deliver('{"t":"midi_inputs","available":false,"inputs":[]}');
    expect(store.midiAvailable).toBe(false);
  });
});

describe('in-flight values (wheel and keys faster than the echo)', () => {
  it('stacks relative changes on the last sent value and yields to external changes', () => {
    const store = new Store();
    const inflight = new InFlight(store, PARAM_IDS);
    store.setValue('g_volume', 100);
    expect(inflight.base('g_volume')).toBe(100);
    inflight.sent('g_volume', 101);
    inflight.sent('g_volume', 102);
    expect(inflight.base('g_volume')).toBe(102);
    store.setValue('g_volume', 101); // echo of the first
    expect(inflight.base('g_volume')).toBe(102);
    store.setValue('g_volume', 102);
    expect(inflight.base('g_volume')).toBe(102);
    inflight.sent('g_volume', 103);
    store.setValue('g_volume', 40); // a CC moved it meanwhile
    expect(inflight.base('g_volume')).toBe(40);
    inflight.dispose();
  });
});

describe('typed entry and trims go to the core as text', () => {
  it('AC-U1.1 typing 12 on a knob gives 127 (clamped); abc changes nothing; TUNE 10 gives 77', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.setParamText('g_volume', '12');
    expect(store.values.g_volume).toBe(127);
    bridge.setParamText('g_volume', 'abc');
    expect(store.values.g_volume).toBe(127);
    bridge.setParamText('g_tune', '10');
    expect(store.values.g_tune).toBe(77);
    expect(store.displays.g_tune).toBe('Tune +10.2 = +10.2 cents');
    bridge.setParamText('u_8', '5');
    expect(store.values.u_8).toBe(5);
    bridge.setParamText('u_8', '9');
    expect(store.values.u_8).toBe(8);
  });

  it('AC-F8.1 trims: 1.50, 9 → 2.00, abc → unchanged, Reset → 0.83; never EDITED', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.setParamText('trim_slow_high', '1.50');
    expect(store.displays.trim_slow_high).toBe('1.50 Hz');
    expect(store.shown.trim_slow_high).toBe('1.50');
    bridge.setParamText('trim_slow_high', '9');
    expect(store.displays.trim_slow_high).toBe('2.00 Hz');
    bridge.setParamText('trim_slow_high', 'abc');
    expect(store.displays.trim_slow_high).toBe('2.00 Hz');
    bridge.resetTrim('trim_slow_high');
    expect(store.displays.trim_slow_high).toBe('0.83 Hz');
    expect(store.edited).toBe(false);
  });
});
