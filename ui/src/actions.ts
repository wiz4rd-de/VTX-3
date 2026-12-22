// Everything a control can ask of the core or the host. The bridge (bridge.ts) implements it by sending protocol
// messages; components never talk to a transport directly.

export interface UiActions {
  /**
   * A param changed by the UI, by bridge key: a registration field, a performance setting, a setting (Mode,
   * Rotary output, Top filters, Computer keyboard play, Zoom, receive channels) or a service trim (in integer steps).
   */
  setParam(key: string, value: number): void;
  /**
   * Typed entry: knobs and drawbars (R-U1) and service trims (§5.5). The raw text goes to the core, which parses
   * it (R-P3), rounds and clamps, or ignores a non-number (the field reverts to the core's display).
   */
  setParamText(key: string, text: string): void;
  /** Start and end of a panel drag (R-S3 gestures). */
  beginGesture(key: string): void;
  endGesture(key: string): void;

  prevSlot(): void;
  nextSlot(): void;
  selectSlot(slot: number): void;
  store(): void;
  storeTo(slot: number): void;
  /** Raw text; the core normalises it (§4.3). */
  rename(slot: number, text: string): void;
  copySlot(from: number, to: number): void;

  /** Load file… (§5.4). */
  loadFile(): void;
  /** A file dropped on the window: only the first file of a drop (F-5). */
  dropFile(file: File): void;
  exportBank(): void;
  exportRegistration(): void;

  resetTrim(key: string): void;
  resetAllTrims(): void;

  /** Standalone: opens JUCE's device selector window. */
  openDeviceSelector(): void;
  /** Web: enables or disables one Web MIDI input. */
  setMidiInput(id: string, enabled: boolean): void;

  /** Computer keyboard (R-K1): one source, always the upper manual. */
  noteOn(note: number): void;
  noteOff(note: number): void;
  /** Releases every computer-keyboard note (blur, play off, text focus, editor close; R-K2). */
  releaseKeys(): void;
  footswitch(): void;

  /** Web: the first user gesture happened (§5.6). */
  start(): void;
}
