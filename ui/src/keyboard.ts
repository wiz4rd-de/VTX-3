// Computer-keyboard play (R-K1, R-K2) and the R-U2 shortcuts. Keys are matched by KeyboardEvent.code only.

/** The subset of KeyboardEvent this module reads. */
export interface KeyEventLike {
  code: string;
  repeat: boolean;
  ctrlKey: boolean;
  metaKey: boolean;
  altKey: boolean;
  shiftKey: boolean;
  isComposing: boolean;
  preventDefault(): void;
}

export type Shortcut = 'manager' | 'settings' | 'store' | 'prev' | 'next' | 'close';

export interface KeyboardHost {
  noteOn(note: number): void;
  noteOff(note: number): void;
  /** Releases every computer-keyboard note at once (one bridge message). */
  releaseKeys(): void;
  /** Space: one footswitch press, which toggles SLOW/FAST in the core. */
  footswitch(): void;
  /** M / F9: request keyboard play on or off. */
  setPlay(on: boolean): void;
  shortcut(s: Shortcut): void;
  isPlayOn(): boolean;
  isTextFieldFocused(): boolean;
  isOverlayOpen(): boolean;
}

/** White keys A S D F G H J K L ; ' → C D E F G A B C D E F (semitones above the base). */
export const WHITE_KEYS: Readonly<Record<string, number>> = {
  KeyA: 0,
  KeyS: 2,
  KeyD: 4,
  KeyF: 5,
  KeyG: 7,
  KeyH: 9,
  KeyJ: 11,
  KeyK: 12,
  KeyL: 14,
  Semicolon: 16,
  Quote: 17,
};

/** Black keys W E T Y U O P → C♯ D♯ F♯ G♯ A♯ C♯ D♯. */
export const BLACK_KEYS: Readonly<Record<string, number>> = {
  KeyW: 1,
  KeyE: 3,
  KeyT: 6,
  KeyY: 8,
  KeyU: 10,
  KeyO: 13,
  KeyP: 15,
};

export const NOTE_KEYS: Readonly<Record<string, number>> = { ...WHITE_KEYS, ...BLACK_KEYS };

export const OCTAVE_DOWN = 'KeyZ';
export const OCTAVE_UP = 'KeyX';
export const FOOTSWITCH = 'Space';
export const PLAY_TOGGLES: readonly string[] = ['KeyM', 'F9'];

export const BASE_START = 60;
export const BASE_MIN = 36;
export const BASE_MAX = 84;
/** Notes above this are not played (R-K1). */
export const NOTE_MAX = 96;

/** R-U2 shortcuts with Alt (Option): code → action. */
export const ALT_SHORTCUTS: Readonly<Record<string, Shortcut>> = {
  KeyB: 'manager',
  Comma: 'settings',
  KeyS: 'store',
  ArrowLeft: 'prev',
  ArrowRight: 'next',
};

/** Every code of the R-K1 map that is captured while play is on. */
export function isMappedCode(code: string): boolean {
  return code in NOTE_KEYS || code === OCTAVE_DOWN || code === OCTAVE_UP || code === FOOTSWITCH || PLAY_TOGGLES.includes(code);
}

const TEXT_INPUT_TYPES = new Set(['text', 'search', 'email', 'url', 'tel', 'password', 'number', '']);

/** True for elements that take typed text (R-K2 "text field"). Duck-typed so it also works on plain objects. */
export function isTextField(el: unknown): boolean {
  if (!el || typeof el !== 'object') return false;
  const e = el as { tagName?: string; type?: string; isContentEditable?: boolean; readOnly?: boolean };
  const tag = (e.tagName ?? '').toUpperCase();
  if (tag === 'TEXTAREA') return !e.readOnly;
  if (tag === 'INPUT') return TEXT_INPUT_TYPES.has((e.type ?? '').toLowerCase()) && !e.readOnly;
  return e.isContentEditable === true;
}

export class ComputerKeyboard {
  private baseNote = BASE_START;
  /** Held mapped keys: code → the note sounding for it, or null when the key sounds nothing. */
  private readonly held = new Map<string, number | null>();

  constructor(private readonly host: KeyboardHost) {}

  /** The current octave base (MIDI note of the A key). Not saved; 60 at every start. */
  get base(): number {
    return this.baseNote;
  }

  /** Notes currently held by the computer keyboard. */
  get heldNotes(): number[] {
    return [...this.held.values()].filter((n): n is number => n !== null);
  }

  keydown(e: KeyEventLike): void {
    const host = this.host;
    if (host.isTextFieldFocused()) return; // the map is suspended entirely

    const anyMod = e.ctrlKey || e.metaKey || e.altKey;
    if (e.altKey && !e.ctrlKey && !e.metaKey) {
      const action = ALT_SHORTCUTS[e.code];
      if (action) {
        e.preventDefault();
        host.shortcut(action);
      }
      return; // with Alt held only the shortcut acts
    }
    if (e.code === 'Escape' && !anyMod) {
      if (host.isOverlayOpen()) {
        e.preventDefault();
        host.shortcut('close');
      }
      return;
    }
    if (anyMod || e.isComposing) return;

    if (PLAY_TOGGLES.includes(e.code)) {
      e.preventDefault();
      if (e.repeat || this.held.has(e.code)) return;
      if (host.isPlayOn()) {
        this.releaseAll();
        host.setPlay(false);
      } else {
        host.setPlay(true);
      }
      this.held.set(e.code, null);
      return;
    }

    if (!host.isPlayOn() || !isMappedCode(e.code)) return;
    e.preventDefault();
    if (e.repeat || this.held.has(e.code)) return;

    if (e.code in NOTE_KEYS) {
      const note = this.baseNote + NOTE_KEYS[e.code];
      if (note <= NOTE_MAX) {
        this.held.set(e.code, note);
        host.noteOn(note);
      } else {
        this.held.set(e.code, null);
      }
    } else if (e.code === OCTAVE_DOWN) {
      this.held.set(e.code, null);
      this.baseNote = Math.max(BASE_MIN, this.baseNote - 12);
    } else if (e.code === OCTAVE_UP) {
      this.held.set(e.code, null);
      this.baseNote = Math.min(BASE_MAX, this.baseNote + 12);
    } else if (e.code === FOOTSWITCH) {
      this.held.set(e.code, null);
      host.footswitch();
    }
  }

  keyup(e: KeyEventLike): void {
    const host = this.host;
    if (this.held.has(e.code)) {
      const note = this.held.get(e.code) ?? null;
      this.held.delete(e.code);
      if (note !== null) host.noteOff(note);
    }
    if (!host.isTextFieldFocused() && host.isPlayOn() && isMappedCode(e.code) && !(e.ctrlKey || e.metaKey || e.altKey)) {
      e.preventDefault();
    }
  }

  /** Releases every held key (blur, play off, text focus, editor close). The octave stays. */
  releaseAll(): void {
    if (this.held.size === 0) return;
    this.held.clear();
    this.host.releaseKeys();
  }
}

/** Minimal DOM surface used by attachKeyboard; `window` and `document` satisfy it. */
export interface KeyboardDom {
  win: EventTarget;
  doc: EventTarget;
}

/**
 * Wires a ComputerKeyboard to the window: keydown/keyup, release on window blur, on a text field gaining focus and
 * on page hide (the editor closing). Returns a function that removes the listeners.
 */
export function attachKeyboard(kb: ComputerKeyboard, dom: KeyboardDom): () => void {
  const down = (e: Event) => kb.keydown(e as unknown as KeyEventLike);
  const up = (e: Event) => kb.keyup(e as unknown as KeyEventLike);
  const release = () => kb.releaseAll();
  const focusIn = (e: Event) => {
    if (isTextField(e.target)) kb.releaseAll();
  };
  dom.win.addEventListener('keydown', down);
  dom.win.addEventListener('keyup', up);
  dom.win.addEventListener('blur', release);
  dom.win.addEventListener('pagehide', release);
  dom.doc.addEventListener('focusin', focusIn);
  return () => {
    dom.win.removeEventListener('keydown', down);
    dom.win.removeEventListener('keyup', up);
    dom.win.removeEventListener('blur', release);
    dom.win.removeEventListener('pagehide', release);
    dom.doc.removeEventListener('focusin', focusIn);
  };
}
