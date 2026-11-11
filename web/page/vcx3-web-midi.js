// @ts-check
// Web MIDI inputs (§4.4, §5.5, R-M1). Requested after the start gesture (§5.6). Every connected input is merged
// unless the user unchecked it; an input seen for the first time is enabled (only unchecked IDs are stored);
// unplugged inputs disappear from the list; an input that disappears, or is unchecked, releases the keys held
// by MIDI sources. The Settings device section is driven by `midi_inputs` messages to the UI.

/**
 * @typedef {object} MidiInputInfo
 * @property {string} id
 * @property {string} name
 * @property {boolean} enabled
 */

/**
 * @typedef {object} WebMidiHooks
 * @property {(available: boolean, inputs: MidiInputInfo[]) => void} report  the device list for the UI
 * @property {(bytes: Uint8Array, timeStamp: number) => void} message  bytes of an enabled input
 * @property {() => void} releaseKeys  release every MIDI-held key (R-M1)
 * @property {(uncheckedIds: string[]) => void} saveUnchecked  persist the unchecked IDs (IndexedDB `devices`)
 */

export class WebMidi {
  /**
   * @param {Iterable<string>} unchecked  stored IDs of the inputs the user unchecked
   * @param {WebMidiHooks} hooks
   */
  constructor(unchecked, hooks) {
    this.unchecked = new Set(unchecked);
    this.hooks = hooks;
    /** @type {MIDIAccess | null} */
    this.access = null;
    /** @type {Map<string, MIDIInput>} inputs currently listened to */
    this.attached = new Map();
    this.requested = false;
  }

  /** Requests Web MIDI (once). Unsupported or denied: the section reads "MIDI not available …" (§5.5). */
  async request() {
    if (this.requested) return;
    this.requested = true;
    const nav = /** @type {Navigator & { requestMIDIAccess?: Navigator['requestMIDIAccess'] }} */ (navigator);
    if (typeof nav.requestMIDIAccess !== 'function') {
      this.hooks.report(false, []);
      return;
    }
    try {
      this.access = await nav.requestMIDIAccess({ sysex: false });
    } catch {
      this.hooks.report(false, []);
      return;
    }
    this.access.onstatechange = () => this.refresh();
    this.refresh();
  }

  /** Re-reads the connected inputs: attaches new ones, drops unplugged ones, reports the list. */
  refresh() {
    const access = this.access;
    if (!access) return;
    /** @type {Map<string, MIDIInput>} */
    const now = new Map();
    access.inputs.forEach((input) => {
      if (input.state !== 'disconnected') now.set(input.id, input);
    });
    let gone = false;
    for (const [id, input] of this.attached) {
      if (now.get(id) === input) continue;
      input.onmidimessage = null;
      this.attached.delete(id);
      if (!now.has(id)) gone = true;
    }
    for (const [id, input] of now) {
      if (this.attached.has(id)) continue;
      // Setting onmidimessage opens the port implicitly (Web MIDI).
      input.onmidimessage = (e) => {
        if (!this.unchecked.has(id) && e.data) this.hooks.message(e.data, e.timeStamp);
      };
      this.attached.set(id, input);
    }
    if (gone) this.hooks.releaseKeys();
    this.report();
  }

  report() {
    /** @type {MidiInputInfo[]} */
    const inputs = [];
    for (const [id, input] of this.attached) inputs.push({ id, name: input.name || id, enabled: !this.unchecked.has(id) });
    this.hooks.report(true, inputs);
  }

  /**
   * A Settings checkbox (`midi_enable`). Unchecking an input releases the MIDI-held keys, as if it had
   * disappeared (its note-offs no longer arrive).
   * @param {string} id
   * @param {boolean} enabled
   */
  setEnabled(id, enabled) {
    const was = !this.unchecked.has(id);
    if (enabled) this.unchecked.delete(id);
    else this.unchecked.add(id);
    if (was !== enabled) {
      this.hooks.saveUnchecked([...this.unchecked]);
      if (!enabled) this.hooks.releaseKeys();
    }
    if (this.access) this.report();
  }
}
