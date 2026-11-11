import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { Bridge } from '../src/bridge';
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

describe('R-S3 snapshot first, then incremental changes', () => {
  it('shows nothing before the snapshot; connect asks for it and applies it', () => {
    const { core, store, bridge } = setup();
    core.values.u_8 = 5;
    core.slot = 7;
    core.name = 'ROCK';
    expect(store.connected).toBe(false);
    bridge.connect();
    expect(core.received[0]).toEqual({ t: 'hello' });
    expect(store.connected).toBe(true);
    expect(store.values.u_8).toBe(5);
    expect(store.displays.u_8).toBe("Upper 8' 5 = -9.0 dB");
    expect(store.shown.u_8).toBe('5');
    expect(store.slotLabel).toBe('7 ROCK');
    expect(store.build).toBe('standalone');
  });

  it('drops incremental messages that arrive before the snapshot', () => {
    const store = new Store();
    const transport = { send: () => {}, listen: () => () => {} };
    const bridge = new Bridge(store, transport, 'desktop');
    bridge.apply({ t: 'param', k: 'u_8', v: 3, d: 'x' });
    bridge.apply({ t: 'slot', v: 9 });
    expect(store.connected).toBe(false);
    expect(store.values.u_8).toBe(0);
    expect(store.slot).toBe(1);
  });

  it('every later change from the core reaches the store', () => {
    const { core, store, bridge } = setup();
    bridge.connect();
    bridge.setParam('u_8', 2);
    expect(store.values.u_8).toBe(2);
    expect(store.edited).toBe(true);
    bridge.setParam('u_sel', 2);
    expect(store.displays['u_sel#2']).toBe('II: selected');
    expect(store.displays['u_sel#0']).toBe('DRAWBAR: off');
    core.values.click = 0;
    bridge.setParam(KEY.mode, 1);
    expect(store.mode).toBe('dual');
  });

  it('a control never writes the store: the value changes only when the core answers', () => {
    const store = new Store();
    const sent: object[] = [];
    let deliver: (m: unknown) => void = () => {};
    const bridge = new Bridge(store, { send: (m) => sent.push(m), listen: (h) => ((deliver = h), () => {}) }, 'desktop');
    bridge.connect();
    deliver({ t: 'snapshot', platform: 'plugin', params: [{ k: 'g_volume', v: 100 }], slot: 1, name: 'INIT', edited: false, names: [] });
    bridge.setParam('g_volume', 101);
    expect(store.values.g_volume).toBe(100);
    deliver({ t: 'param', k: 'g_volume', v: 101, d: 'Volume 8.0 = -2.0 dB' });
    expect(store.values.g_volume).toBe(101);
    expect(sent).toContainEqual({ t: 'set', k: 'g_volume', v: 101 });
  });

  it('malformed messages are ignored', () => {
    for (const m of [null, 3, 'nope', '{"t":', { t: 'param', k: 'u_8' }, { t: 'param', k: 'u_8', v: 1.5 }, { t: 'zzz' }, []]) {
      expect(decode(m), JSON.stringify(m)).toBeNull();
    }
    expect(decode('{"t":"slot","v":4}')).toEqual({ t: 'slot', v: 4 });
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

  it('status messages follow the §5.3 priority', () => {
    const { store, bridge } = setup();
    bridge.connect();
    bridge.apply({ t: 'status', kind: 'could_not_save_state', active: true, s: 'Could not save state: Disk full' });
    expect(store.statusMessage).toBe('Could not save state: Disk full');
    expect(store.saveError).toBe('Could not save state: Disk full');
    bridge.apply({ t: 'status', kind: 'no_audio_output', active: true, s: 'No audio output available.' });
    expect(store.statusMessage).toBe('No audio output available.');
    bridge.apply({ t: 'status', kind: 'not_saved_in_browser', active: true, s: 'Changes will not be saved in this browser.' });
    expect(store.statusMessage).toBe('Changes will not be saved in this browser.');
    bridge.apply({ t: 'status', kind: 'not_saved_in_browser', active: false, s: '' });
    bridge.apply({ t: 'status', kind: 'no_audio_output', active: false, s: '' });
    expect(store.statusMessage).toBe('Could not save state: Disk full');
    bridge.apply({ t: 'status', kind: 'could_not_save_state', active: false, s: '' });
    expect(store.statusMessage).toBeNull();
    expect(store.saveError).toBeNull();
  });
});

describe('slots, names and manager actions', () => {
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
    expect(core.received).toContainEqual({ t: 'rename', slot: 4, s: 'é😀abcdefghijklm' });
    expect(store.names[3]).toBe('??abcdefghij');
  });

  it('dropping a row onto itself sends nothing; onto another copies', () => {
    const { core, store, bridge } = setup();
    core.bank[1].name = 'JAZZ';
    bridge.connect();
    bridge.copySlot(2, 2);
    expect(core.received.filter((m) => m.t === 'copy')).toHaveLength(0);
    bridge.copySlot(2, 9);
    expect(store.names[8]).toBe('JAZZ');
  });

  it('a file larger than 1 MiB is sent truncated to 1 MiB + 1 byte so the core rejects it', async () => {
    const sent: { t: string; data?: string; name?: string }[] = [];
    const store = new Store();
    const bridge = new Bridge(store, { send: (m) => sent.push(m as never), listen: () => () => {} }, 'web');
    const big = new File([new Uint8Array(3 * 1024 * 1024)], 'huge.vcx3bank');
    bridge.dropFile(big);
    await vi.waitFor(() => expect(sent).toHaveLength(1));
    const msg = sent[0];
    expect(msg.t).toBe('import');
    expect(msg.name).toBe('huge.vcx3bank');
    expect(atob(msg.data!).length).toBe(1024 * 1024 + 1);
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
    bridge.setParamText('trim_slow_high', '9');
    expect(store.displays.trim_slow_high).toBe('2.00 Hz');
    bridge.setParamText('trim_slow_high', 'abc');
    expect(store.displays.trim_slow_high).toBe('2.00 Hz');
    bridge.resetTrim('trim_slow_high');
    expect(store.displays.trim_slow_high).toBe('0.83 Hz');
    expect(store.edited).toBe(false);
  });
});
