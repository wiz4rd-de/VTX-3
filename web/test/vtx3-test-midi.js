// @ts-check
// Test double for navigator.requestMIDIAccess (SPEC §10): grants access to fake inputs into which a test can
// inject messages, connect and unplug inputs, or rejects / removes the API. Test builds only (web/serve.mjs
// --test); never part of ui/public or ui/dist.

/**
 * @typedef {object} MidiDoubleConfig
 * @property {'grant' | 'reject' | 'absent'} [mode]  grant (default), reject the request, or no Web MIDI at all
 * @property {{ id: string, name: string }[]} [inputs]  inputs present when access is granted
 */

class FakeInput {
  /**
   * @param {string} id
   * @param {string} name
   */
  constructor(id, name) {
    this.id = id;
    this.name = name;
    this.manufacturer = 'VTX-3 test';
    this.version = '1';
    this.type = 'input';
    /** @type {'connected' | 'disconnected'} */
    this.state = 'connected';
    /** @type {'open' | 'closed' | 'pending'} */
    this.connection = 'closed';
    /** @type {((e: { data: Uint8Array, timeStamp: number }) => void) | null} */
    this.handler = null;
  }
  get onmidimessage() {
    return this.handler;
  }
  set onmidimessage(h) {
    this.handler = h;
    if (h) this.connection = 'open';
  }
  open() {
    this.connection = 'open';
    return Promise.resolve(this);
  }
  close() {
    this.connection = 'closed';
    return Promise.resolve(this);
  }
  /** @param {number[]} bytes */
  receive(bytes) {
    this.handler?.({ data: new Uint8Array(bytes), timeStamp: performance.now() });
  }
}

class FakeAccess {
  constructor() {
    /** @type {Map<string, FakeInput>} */
    this.inputs = new Map();
    this.outputs = new Map();
    this.sysexEnabled = false;
    /** @type {((e: { port: FakeInput }) => void) | null} */
    this.onstatechange = null;
  }
  /** @param {FakeInput} port */
  changed(port) {
    this.onstatechange?.({ port });
  }
}

/**
 * Installs the double on `navigator` and returns its controls (exposed as window.__vtx3Test.midi).
 * @param {MidiDoubleConfig | undefined} config
 */
export function installMidiDouble(config) {
  const mode = config?.mode ?? 'grant';
  const access = new FakeAccess();
  for (const i of config?.inputs ?? [{ id: 'test-input-1', name: 'VTX-3 Test Keyboard' }]) {
    access.inputs.set(i.id, new FakeInput(i.id, i.name));
  }
  let requests = 0;
  const request = async () => {
    requests++;
    if (mode === 'reject') throw new DOMException('Web MIDI permission denied (test double)', 'NotAllowedError');
    return access;
  };
  Object.defineProperty(navigator, 'requestMIDIAccess', {
    configurable: true,
    writable: true,
    value: mode === 'absent' ? undefined : request,
  });
  return {
    /** Number of requestMIDIAccess calls so far. */
    requests: () => requests,
    /**
     * Delivers one MIDI message from an input.
     * @param {string} id
     * @param {number[]} bytes
     */
    inject(id, bytes) {
      const input = access.inputs.get(id);
      if (!input || input.state !== 'connected') throw new Error(`no connected test input ${id}`);
      input.receive(bytes);
    },
    /**
     * Plugs in an input.
     * @param {string} id
     * @param {string} name
     */
    connect(id, name) {
      const input = new FakeInput(id, name);
      access.inputs.set(id, input);
      access.changed(input);
    },
    /**
     * Unplugs an input (it leaves the map, as in Chrome).
     * @param {string} id
     */
    disconnect(id) {
      const input = access.inputs.get(id);
      if (!input) return;
      input.state = 'disconnected';
      access.inputs.delete(id);
      access.changed(input);
    },
    /** Whether the page listens to an input. */
    listening: (/** @type {string} */ id) => access.inputs.get(id)?.handler != null,
  };
}
