// @ts-check
// Web persistence (R-D3, F-7): IndexedDB database `vtx3`, object store `state`, key `current` = the state blob
// (§4.7), key `devices` = the IDs of the Web MIDI inputs the user unchecked (§4.4). Saves follow the F-7
// schedule: 1 s after the last change, at least every 5 s during continuous changes, plus a final save when the
// page is hidden or left. Without IndexedDB, or when a write fails, VTX-3 keeps running in memory.

export const DB_NAME = 'vtx3';
export const STORE_NAME = 'state';
export const KEY_STATE = 'current';
export const KEY_DEVICES = 'devices';

export const SAVE_DELAY_MS = 1000;
export const SAVE_MAX_MS = 5000;
const OPEN_TIMEOUT_MS = 5000;

/**
 * What was found at start-up.
 * @typedef {object} StoredState
 * @property {IDBDatabase | null} db  null: IndexedDB is unavailable (missing, blocked or failing to open)
 * @property {Uint8Array | null} state  the stored blob; null when nothing is stored
 * @property {string[]} devices  IDs of unchecked Web MIDI inputs
 */

/**
 * @template T
 * @param {Promise<T>} p
 * @param {number} ms
 * @returns {Promise<T>}
 */
function withTimeout(p, ms) {
  return new Promise((resolve, reject) => {
    const t = setTimeout(() => reject(new Error('IndexedDB did not answer')), ms);
    p.then(
      (v) => {
        clearTimeout(t);
        resolve(v);
      },
      (e) => {
        clearTimeout(t);
        reject(e);
      },
    );
  });
}

/**
 * @param {IDBFactory} idb
 * @returns {Promise<IDBDatabase>}
 */
function openDb(idb) {
  return new Promise((resolve, reject) => {
    const req = idb.open(DB_NAME, 1);
    req.onupgradeneeded = () => {
      if (!req.result.objectStoreNames.contains(STORE_NAME)) req.result.createObjectStore(STORE_NAME);
    };
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error ?? new Error('IndexedDB open failed'));
    req.onblocked = () => reject(new Error('IndexedDB open blocked'));
  });
}

/**
 * @param {IDBDatabase} db
 * @param {string} key
 * @returns {Promise<unknown>}
 */
function read(db, key) {
  return new Promise((resolve, reject) => {
    const req = db.transaction(STORE_NAME, 'readonly').objectStore(STORE_NAME).get(key);
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error ?? new Error('IndexedDB read failed'));
  });
}

/**
 * A stored state value as bytes. Anything that is not binary was written by something else: it is handed to
 * the core as a one-byte blob, which fails the §4.7 checks (reset with the notice "State was reset.").
 * @param {unknown} v
 * @returns {Uint8Array | null}
 */
function blobBytes(v) {
  if (v === undefined || v === null) return null;
  if (v instanceof Uint8Array) return v;
  if (v instanceof ArrayBuffer) return new Uint8Array(v);
  if (ArrayBuffer.isView(v)) return new Uint8Array(v.buffer, v.byteOffset, v.byteLength);
  return new Uint8Array(1);
}

/**
 * Opens the database and reads both keys. Never rejects: failures yield `db: null` (no IndexedDB) or empty
 * values (unreadable entries).
 * @returns {Promise<StoredState>}
 */
export async function openStore() {
  /** @type {StoredState} */
  const none = { db: null, state: null, devices: [] };
  let idb;
  try {
    idb = globalThis.indexedDB;
  } catch {
    return none;
  }
  if (!idb || typeof idb.open !== 'function') return none;
  let db;
  try {
    db = await withTimeout(openDb(idb), OPEN_TIMEOUT_MS);
  } catch {
    return none;
  }
  let state = null;
  /** @type {string[]} */
  let devices = [];
  try {
    state = blobBytes(await withTimeout(read(db, KEY_STATE), OPEN_TIMEOUT_MS));
  } catch {
    state = null;
  }
  try {
    const d = await withTimeout(read(db, KEY_DEVICES), OPEN_TIMEOUT_MS);
    if (Array.isArray(d)) devices = d.filter((x) => typeof x === 'string');
  } catch {
    devices = [];
  }
  return { db, state, devices };
}

/**
 * Writes one key; resolves when the transaction has committed.
 * @param {IDBDatabase} db
 * @param {string} key
 * @param {unknown} value
 * @returns {Promise<void>}
 */
export function write(db, key, value) {
  return new Promise((resolve, reject) => {
    /** @type {IDBTransaction} */
    let tx;
    try {
      tx = db.transaction(STORE_NAME, 'readwrite');
      tx.objectStore(STORE_NAME).put(value, key);
    } catch (e) {
      reject(e);
      return;
    }
    tx.oncomplete = () => resolve();
    tx.onerror = () => reject(tx.error ?? new Error('IndexedDB write failed'));
    tx.onabort = () => reject(tx.error ?? new Error('IndexedDB write aborted'));
    // Commit now: a final save started in pagehide must not wait for the end of the task.
    if (typeof tx.commit === 'function') tx.commit();
  });
}

/** The browser's error text of a failed write (§5.3 "‹reason›"). */
export function reasonOf(/** @type {unknown} */ e) {
  if (e && typeof e === 'object' && 'message' in e && typeof e.message === 'string' && e.message !== '') return e.message;
  if (e && typeof e === 'object' && 'name' in e && typeof e.name === 'string' && e.name !== '') return e.name;
  return 'unknown error';
}

/**
 * The F-7 save schedule. `changed()` is called for every change to a saved value; `save()` runs 1 s after
 * the last change, but no later than 5 s after the first unsaved change. `flush()` saves at once if anything
 * is unsaved (page hidden or left).
 */
export class SaveSchedule {
  /**
   * @param {() => void} save
   * @param {() => number} [now]
   */
  constructor(save, now = () => performance.now()) {
    this.save = save;
    this.now = now;
    /** @type {number | null} time of the first unsaved change */
    this.first = null;
    /** @type {ReturnType<typeof setTimeout> | null} */
    this.timer = null;
  }

  changed() {
    const t = this.now();
    if (this.first === null) this.first = t;
    const due = Math.min(t + SAVE_DELAY_MS, this.first + SAVE_MAX_MS);
    if (this.timer !== null) clearTimeout(this.timer);
    this.timer = setTimeout(() => this.flush(), Math.max(0, due - t));
  }

  /** True while a change has not been saved. */
  get pending() {
    return this.first !== null;
  }

  flush() {
    if (this.timer !== null) clearTimeout(this.timer);
    this.timer = null;
    if (this.first === null) return;
    this.first = null;
    this.save();
  }
}
