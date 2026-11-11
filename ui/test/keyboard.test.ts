import { beforeEach, describe, expect, it } from 'vitest';
import {
  BLACK_KEYS,
  ComputerKeyboard,
  WHITE_KEYS,
  attachKeyboard,
  isTextField,
  type KeyEventLike,
  type KeyboardHost,
  type Shortcut,
} from '../src/keyboard';

interface Rec {
  log: string[];
  play: boolean;
  text: boolean;
  overlay: boolean;
}

function makeHost(rec: Rec): KeyboardHost {
  return {
    noteOn: (n) => rec.log.push(`on ${n}`),
    noteOff: (n) => rec.log.push(`off ${n}`),
    releaseKeys: () => rec.log.push('release'),
    footswitch: () => rec.log.push('footswitch'),
    setPlay: (on) => {
      rec.log.push(`play ${on}`);
      rec.play = on;
    },
    shortcut: (s: Shortcut) => rec.log.push(`shortcut ${s}`),
    isPlayOn: () => rec.play,
    isTextFieldFocused: () => rec.text,
    isOverlayOpen: () => rec.overlay,
  };
}

type KeyOpts = Partial<Omit<KeyEventLike, 'preventDefault'>>;

class Ev implements KeyEventLike {
  code: string;
  repeat = false;
  ctrlKey = false;
  metaKey = false;
  altKey = false;
  shiftKey = false;
  isComposing = false;
  prevented = false;
  constructor(code: string, o: KeyOpts = {}) {
    this.code = code;
    Object.assign(this, o);
  }
  preventDefault() {
    this.prevented = true;
  }
}

let rec: Rec;
let kb: ComputerKeyboard;

function down(code: string, o: KeyOpts = {}): Ev {
  const e = new Ev(code, o);
  kb.keydown(e);
  return e;
}

function up(code: string, o: KeyOpts = {}): Ev {
  const e = new Ev(code, o);
  kb.keyup(e);
  return e;
}

function tap(code: string, o: KeyOpts = {}) {
  down(code, o);
  up(code, o);
}

beforeEach(() => {
  rec = { log: [], play: true, text: false, overlay: false };
  kb = new ComputerKeyboard(makeHost(rec));
});

describe('AC-K1.1 computer keyboard map (play on)', () => {
  it('AC-K1.1 white keys A S D F G H J K L ; \' play C D E F G A B C D E F from base 60', () => {
    const expected = [60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77];
    const codes = ['KeyA', 'KeyS', 'KeyD', 'KeyF', 'KeyG', 'KeyH', 'KeyJ', 'KeyK', 'KeyL', 'Semicolon', 'Quote'];
    expect(Object.keys(WHITE_KEYS)).toEqual(codes);
    codes.forEach((code, i) => {
      rec.log = [];
      const d = down(code);
      expect(d.prevented).toBe(true);
      expect(rec.log).toEqual([`on ${expected[i]}`]);
      up(code);
      expect(rec.log).toEqual([`on ${expected[i]}`, `off ${expected[i]}`]);
    });
  });

  it('AC-K1.1 black keys W E T Y U O P play C# D# F# G# A# C# D#', () => {
    const expected = [61, 63, 66, 68, 70, 73, 75];
    const codes = ['KeyW', 'KeyE', 'KeyT', 'KeyY', 'KeyU', 'KeyO', 'KeyP'];
    expect(Object.keys(BLACK_KEYS)).toEqual(codes);
    codes.forEach((code, i) => {
      rec.log = [];
      tap(code);
      expect(rec.log).toEqual([`on ${expected[i]}`, `off ${expected[i]}`]);
    });
  });

  it('AC-K1.1 Z / X move the base in 12s within 36…84', () => {
    expect(kb.base).toBe(60);
    tap('KeyZ');
    expect(kb.base).toBe(48);
    tap('KeyA');
    expect(rec.log).toEqual(['on 48', 'off 48']);
    for (let i = 0; i < 5; i++) tap('KeyZ');
    expect(kb.base).toBe(36);
    for (let i = 0; i < 9; i++) tap('KeyX');
    expect(kb.base).toBe(84);
    expect(rec.log).toEqual(['on 48', 'off 48']); // octave keys play nothing
  });

  it('AC-K1.1 notes above 96 are not played', () => {
    for (let i = 0; i < 2; i++) tap('KeyX');
    expect(kb.base).toBe(84);
    rec.log = [];
    tap('KeyK'); // 84 + 12 = 96: played
    tap('KeyL'); // 98: not played
    tap('Semicolon'); // 100
    tap('KeyP'); // 99
    expect(rec.log).toEqual(['on 96', 'off 96']);
  });

  it('AC-K1.1 Space is the footswitch: each press toggles once', () => {
    const d = down('Space');
    down('Space', { repeat: true });
    up('Space');
    tap('Space');
    expect(d.prevented).toBe(true);
    expect(rec.log).toEqual(['footswitch', 'footswitch']);
  });

  it('AC-K1.1 M and F9 toggle keyboard play', () => {
    tap('KeyM');
    expect(rec.play).toBe(false);
    tap('KeyA');
    tap('F9');
    expect(rec.play).toBe(true);
    expect(rec.log).toEqual(['play false', 'play true']);
  });

  it('AC-K1.1 Shift does not change the map', () => {
    tap('KeyA', { shiftKey: true });
    expect(rec.log).toEqual(['on 60', 'off 60']);
  });
});

describe('AC-K2.1 computer keyboard behaviour', () => {
  it('AC-K2.1 key repeat sends no second note-on', () => {
    down('KeyA');
    const r = down('KeyA', { repeat: true });
    down('KeyA'); // already held
    up('KeyA');
    expect(r.prevented).toBe(true);
    expect(rec.log).toEqual(['on 60', 'off 60']);
  });

  it('AC-K2.1 an octave change while a key is held releases the original note', () => {
    down('KeyA');
    tap('KeyX');
    up('KeyA');
    tap('KeyA');
    expect(rec.log).toEqual(['on 60', 'off 60', 'on 72', 'off 72']);
  });

  it('AC-K2.1 window blur releases all keys', () => {
    const win = new EventTarget();
    const doc = new EventTarget();
    const detach = attachKeyboard(kb, { win, doc });
    down('KeyA');
    down('KeyS');
    win.dispatchEvent(new Event('blur'));
    expect(rec.log).toEqual(['on 60', 'on 62', 'release']);
    up('KeyA');
    expect(rec.log).toHaveLength(3);
    detach();
  });

  it('AC-K2.1 a text field gaining focus releases all keys and suspends the map', () => {
    const win = new EventTarget();
    const doc = new EventTarget();
    const detach = attachKeyboard(kb, { win, doc });
    down('KeyD');
    const focus = new Event('focusin');
    Object.defineProperty(focus, 'target', { value: { tagName: 'INPUT', type: 'text' } });
    doc.dispatchEvent(focus);
    expect(rec.log).toEqual(['on 64', 'release']);
    rec.text = true;
    const typed = down('KeyF');
    const m = down('KeyM');
    expect(typed.prevented).toBe(false);
    expect(m.prevented).toBe(false);
    expect(rec.play).toBe(true);
    expect(rec.log).toEqual(['on 64', 'release']);
    detach();
  });

  it('AC-K2.1 toggling play off releases all keys', () => {
    down('KeyA');
    down('KeyW');
    tap('KeyM');
    expect(rec.log).toEqual(['on 60', 'on 61', 'release', 'play false']);
    up('KeyA');
    expect(rec.log).toHaveLength(4);
  });

  it('AC-K2.1 releaseAll (play turned off elsewhere, editor closing) releases held notes', () => {
    down('KeyA');
    kb.releaseAll();
    expect(rec.log).toEqual(['on 60', 'release']);
    kb.releaseAll(); // nothing held: nothing to send
    expect(rec.log).toEqual(['on 60', 'release']);
    const win = new EventTarget();
    const detach = attachKeyboard(kb, { win, doc: new EventTarget() });
    down('KeyS');
    win.dispatchEvent(new Event('pagehide'));
    expect(rec.log).toEqual(['on 60', 'release', 'on 62', 'release']);
    detach();
  });

  it('AC-K2.1 Ctrl+A plays no note and is not captured', () => {
    const e = down('KeyA', { ctrlKey: true });
    expect(e.prevented).toBe(false);
    down('KeyA', { metaKey: true });
    down('KeyZ', { ctrlKey: true });
    down('Space', { metaKey: true });
    expect(rec.log).toEqual([]);
    expect(kb.base).toBe(60);
  });

  it('AC-K2.1 isComposing plays no note', () => {
    const e = down('KeyA', { isComposing: true });
    expect(e.prevented).toBe(false);
    expect(rec.log).toEqual([]);
  });

  it('AC-K2.1 Tab is never captured, so focus moves', () => {
    for (const play of [true, false]) {
      rec.play = play;
      const d = down('Tab');
      const s = down('Tab', { shiftKey: true });
      const u = up('Tab');
      expect(d.prevented || s.prevented || u.prevented).toBe(false);
    }
    expect(rec.log).toEqual([]);
  });

  it('AC-K2.1 with play off, mapped keys are not captured (Space activates focused buttons)', () => {
    rec.play = false;
    const a = down('KeyA');
    const sp = down('Space');
    up('Space');
    expect(a.prevented).toBe(false);
    expect(sp.prevented).toBe(false);
    expect(rec.log).toEqual([]);
  });

  it('AC-K2.1 Enter is not captured, so it activates focused buttons while play is on', () => {
    const e = down('Enter');
    expect(e.prevented).toBe(false);
    expect(rec.log).toEqual([]);
  });

  it('AC-K2.1 a note-off arrives for a key released while a modifier is held', () => {
    down('KeyA');
    up('KeyA', { ctrlKey: true });
    expect(rec.log).toEqual(['on 60', 'off 60']);
  });
});

describe('R-U2 shortcuts', () => {
  it('AC-U2.1 Alt shortcuts act, are captured and never play', () => {
    const cases: [string, Shortcut][] = [
      ['KeyB', 'manager'],
      ['Comma', 'settings'],
      ['KeyS', 'store'],
      ['ArrowLeft', 'prev'],
      ['ArrowRight', 'next'],
    ];
    for (const [code, action] of cases) {
      rec.log = [];
      const e = down(code, { altKey: true });
      up(code, { altKey: true });
      expect(e.prevented).toBe(true);
      expect(rec.log).toEqual([`shortcut ${action}`]);
    }
    rec.log = [];
    const a = down('KeyA', { altKey: true }); // Alt held: only shortcuts act
    expect(a.prevented).toBe(false);
    expect(rec.log).toEqual([]);
  });

  it('AC-U2.1 Esc closes an open overlay and does nothing otherwise', () => {
    const none = down('Escape');
    expect(none.prevented).toBe(false);
    rec.overlay = true;
    const e = down('Escape');
    expect(e.prevented).toBe(true);
    expect(rec.log).toEqual(['shortcut close']);
  });

  it('shortcuts are suspended while a text field is focused', () => {
    rec.text = true;
    rec.overlay = true;
    down('KeyB', { altKey: true });
    down('Escape');
    expect(rec.log).toEqual([]);
  });
});

describe('isTextField', () => {
  it('recognises text inputs, textareas and contenteditable, not buttons or checkboxes', () => {
    expect(isTextField({ tagName: 'INPUT', type: 'text' })).toBe(true);
    expect(isTextField({ tagName: 'input', type: '' })).toBe(true);
    expect(isTextField({ tagName: 'TEXTAREA' })).toBe(true);
    expect(isTextField({ tagName: 'DIV', isContentEditable: true })).toBe(true);
    expect(isTextField({ tagName: 'INPUT', type: 'checkbox' })).toBe(false);
    expect(isTextField({ tagName: 'BUTTON' })).toBe(false);
    expect(isTextField({ tagName: 'SELECT' })).toBe(false);
    expect(isTextField(null)).toBe(false);
  });
});
