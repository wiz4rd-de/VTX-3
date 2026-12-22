# VTX-3 architecture

This document is the contract between the foundation (slices S0/S1) and the parallel slices. `SPEC.md` is
binding for behaviour; this file is binding for interfaces, file ownership and protocols. Section numbers
(§, R-, F-, AC-) refer to `SPEC.md`.

Contents: 1 Module map · 2 File ownership · 3 Build and test · 4 Threading and snapshot model · 5 Event timing ·
6 Command catalogue · 7 Event catalogue · 8 Parameters · 9 Signal chain and stage contract · 10 Test interface ·
11 Panel model contract · 12 UI bridge protocol

---

## 1. Module map

```
CMakeLists.txt  cmake/                    build (options VTX3_BUILD_PLUGIN / _WEB / _TESTS), determinism flags, embedding
core/include/vtx3/                        public API of vtx3_core
  instrument.h   Instrument, Mode (§9.4) + idle(), postFromAudio()
  command.h      Command, CommandType, Source            event.h      Event, EventType, NoticeKind
  params.h       Param (all 47 values), ParamInfo table   state.h      Registration, NamedRegistration, CoreState, StateBlob
  state_codec.h  decodeState / encodeState / firstRunState / initRegistration
  text.h         R-P3 formatting & parsing, §4.3 names, notice texts
  files.h        §4.5 file parsing, canonical writing, export names
  bridge.h       UI bridge codec (JSON <-> Commands/Events), BridgeHost, Platform
  test_access.h  test-only interface (§9.4), Point enum        rt_check.h   rt::Mutex / logMessage / RealtimeScope
core/organ/                               DSP (namespace vtx3::organ)
  constants.h harp_table.h                every §7 constant (tagged R/S/C/D); the R-E4 and R-E6 tables
  dmath.h/.cpp                            deterministic math (R-E14)
  blocks.h smoothers.h probe.h/.cpp       buffers, FrameCtx, EngineParams; 5 ms ramp / 1-pole; capture/injection points
  tonegen keyscan buses                   R-E2, R-E3, R-E4                      (foundation, done)
  filters summers mixer percussion click  R-E5, R-E6, R-E7, R-E8, R-E9           (Engine A)
  overdrive tone decimator rotary output  R-E10, R-E1 decimator, R-E11, R-E12    (Engine B)
  organ.h/.cpp                            the chain glue and probe points        (foundation, frozen)
core/panel/                               panel model, text, files, state codec, bridge  (Panel)
core/src/                                 instrument glue: queues, token, frame loop, MIDI parser, params table, test access
tests/common/  tests/engine/  tests/panel/  tests/golden/   Catch2 tests; helpers; golden data
tools/harp_golden.py                      independent generator of tests/golden/harp_61x9.txt (AC-E4.1)
cmake/Versions.cmake                      the AudioPluginsCore pin: JUCE (plugin builds), Catch2, pluginval
tests/aliasing/                           AC-E1.5, AudioPluginsCore's aliasing meter on the plugin (C++20)
```

Later slices add `plugin/` (S10), `web/` (S11), `ui/` (S9), `banks/` and `tools/make_default_bank.py` (S7),
`.github/workflows/` (S13).

## 2. File ownership for the parallel slices

Every agent edits only the files listed for it and may create new files inside its own directories. Foundation
files are frozen: if one needs a change, report it to the orchestrator instead of editing it. CMake globs every
`core/organ/*.cpp`, `core/panel/*.cpp`, `core/src/*.cpp`, `tests/{engine,panel,common}/*.cpp` and
`tests/golden/*.txt`, so nobody needs to edit a CMake file to add sources, tests or golden data (re-run the
configure step after adding a file).

| Owner | Files (edit) | New files allowed |
| --- | --- | --- |
| **Foundation** (frozen) | everything under `cmake/`, `core/CMakeLists.txt`, `core/src/*`, `core/include/vtx3/{instrument,command,event,params,state,test_access,vtx3}.h`, `core/organ/{blocks,smoothers,probe,dmath,constants,harp_table,tonegen,keyscan,buses,organ}.*`, `tests/CMakeLists.txt`, `tests/common/*`, `tests/check_determinism.cmake`, `tests/run_wasm_tests.sh`, `tools/harp_golden.py` | — |
| **Engine A** (S2+S3: R-E5, R-E6, R-E7, R-E8, R-E9, R-E13) | `core/organ/{filters,summers,mixer,percussion,click}.{h,cpp}` (keep every public member; add private members/helpers freely) | `core/organ/a_*.{h,cpp}` helpers; `tests/engine/test_a_*.cpp` |
| **Engine B** (S4+S5: R-E1 decimator/latency/ramps, R-E10, R-E11, R-E12) | `core/organ/{overdrive,tone,decimator,rotary,output}.{h,cpp}` (same rule) | `core/organ/b_*.{h,cpp}`; `tests/engine/test_b_*.cpp` |
| **Panel** (S6+S7) | `core/panel/*`, `core/include/vtx3/{text,files,state_codec,bridge}.h` (keep the declared functions; add more) | `core/panel/*`, `banks/**`, `tools/make_default_bank.py`, `docs/STATE.md`, `tests/panel/test_p_*.cpp` |
| **UI** (S9) | `ui/**`, root `package.json` (S11 may add scripts) | `ui/**` |

Shared read-only inputs: `constants.h` (all §7 constants; a (D) retune happens only in S8), `harp_table.h`,
`smoothers.h` (use these smoothers, never a private copy), `dmath.h` (the only allowed transcendental functions),
`tests/common/*` (helpers; ask the orchestrator for additions).

**Test names.** Every `TEST_CASE` name is unique across the binary (Catch2 rejects duplicates) and contains the
AC ID it covers, e.g. `TEST_CASE("AC-E5.1 fixed filters match the analytic network", "[engine]")`. Tag native-only
tests `[native]`. Which slice writes which AC test:

| Slice | AC tests |
| --- | --- |
| Foundation (done) | AC-E2.1, AC-E2.2, AC-E2.3, AC-E2.4, AC-E3.1, AC-E3.2, AC-E3.3, AC-E4.1, AC-E4.2, AC-E4.3, AC-M2.1, AC-E1.2 (note-only stream) |
| Engine A | AC-E5.1, AC-E5.2, AC-E6.1, AC-E7.1–E7.4, AC-E8.1–E8.4, AC-E9.1 (gate length, spectrum), AC-E9.2, AC-E9.3, AC-E13.1 |
| Engine B | AC-E1.1, AC-E1.4, AC-E10.1–E10.3, AC-E11.1–E11.6, AC-E12.1 |
| Panel | AC-M1.1–M1.7, AC-P2.1 (core), AC-P3.1 (core strings), AC-P4.1, AC-S1.1 (command/bridge/CC), AC-S2.1, AC-F3.1/F4.1/F6.1/F8.1 (core), AC-D1.1, AC-D1.2, AC-D4.1, AC-D5.1, AC-D5.2, AC-D6.1 |
| S8 (later) | AC-E1.2 (full stream), AC-E1.3, AC-E9.1 (level, `CLICK_AMP_V`), AC-E14.1–E14.3 |

The foundation's `tests/engine/test_timing.cpp` (AC-E1.2) renders a registration with percussion, click,
overdrive, tone and the rotary effect at block sizes 1…8192: it must keep passing as the blocks are filled in.

## 3. Build and test

Native (any OS; `ctest` runs each Catch2 case separately plus the determinism lint):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_TESTS=ON
cmake --build build -j14
ctest --test-dir build -j14 --output-on-failure
build/tests/vtx3_tests "AC-E5.1*"          # one test; "[engine]" for a tag
```

WASM (same binary compiled with emcc 6.0.13, run under Node; `[native]` tests excluded):

```sh
tests/run_wasm_tests.sh                    # build-wasm/, all non-native tests, sharded over all CPUs
tests/run_wasm_tests.sh "AC-E5.1*"         # a test spec
```

- Targets: `vtx3_core` (release core, used by plugin/web) and `vtx3_core_test` (same sources with
  `VTX3_TEST_BUILD=1`: the test interface and probes). `vtx3_tests` links `vtx3_core_test` and Catch2 (the version AudioPluginsCore pins).
- Every target whose code computes rendered output **or test inputs** is compiled with the determinism flags
  (`-ffp-contract=off`, no fast-math; MSVC `/fp:precise`). Test generators must be deterministic too: the
  same test computes the same inputs natively and under WASM.
- Golden/test data: put text files in `tests/golden/`; they are embedded and readable with
  `vtx3test::goldenText("<file stem>")` in both builds. `NODERAWFS` is also enabled for the WASM test binary.
- The determinism lint (`tests/check_determinism.cmake`, CTest `determinism_lint`) fails on any call of a
  platform math function other than `sqrt fabs floor ceil trunc fmod` (also `round`, `ldexp`, ... — use
  `dmath::round`, `dmath::ldexp`) and on `long double` anywhere under `core/`.
- Do not create GitHub Actions workflows (S13 does, under the CI policy). Never rely on CI for a ticket:
  run the native suite and `tests/run_wasm_tests.sh` locally.

## 4. Threading and snapshot model

`vtx3_core` owns all state. Roles:

| Role | Calls | Typical thread |
| --- | --- | --- |
| audio | `render`, `midi`, `postFromAudio` | plugin `processBlock`, JUCE device callback, AudioWorklet `process` |
| producer | `post` (exactly one thread) | message thread (UI bridge); web: the page's main thread |
| consumer | `pollEvent`, `idle` (exactly one thread) | message-thread timer (30–60 Hz); web: main-thread timer |
| host | `saveState`, `loadState` (not concurrently with each other) | plugin host thread, standalone save timer |
| setup | constructor, `prepare` (audio stopped) | host thread |

Mechanisms (all lock-free, allocation-free after construction):

- **Command queue**: SPSC ring of 1024 `Command`s (64 bytes each). `post()` returns false when full; the
  producer retries later (never blocks the audio thread). `post()` stamps a global sequence number.
- **Event queue**: SPSC ring of 4096 `Event`s. On overflow events are dropped and an `EventsLost` event is
  delivered after the last stored event (its slot is reserved). A consumer that sees `EventsLost` posts
  `RequestSnapshot` to resynchronise (and the plugin re-reads all 32 parameter values from that snapshot).
- **Ownership token**: an atomic owner flag. `render()` try-acquires it once per call and releases it at the
  end; `idle()`, `loadState()` (via `idle()`) and `prepare()` acquire it from other threads. Whoever holds it is
  the only code touching the panel model, the key holds and the pending-input list. If `render()` loses the
  race (only possible while `idle()` runs at an audio restart), it renders that block with the previous
  parameters and latches nothing new; inputs wait for the next boundary it owns.
- **Inputs while no audio runs**: `idle()` (addition 1). Call it from the consumer's timer. It does nothing
  while audio is running; it applies everything pending immediately when `render()` has not been called since
  the last `prepare()` (always true right after construction) or when no `render()` has happened for 500 ms of
  the caller's clock. Applied immediately means: as if at a frame boundary, in order; the engine sees the new
  parameters at its next frame boundary. Tests that do not render call `idle()`.
- **Host parameter changes** read on the audio thread: `postFromAudio()` (addition 2), called before
  `render()` of the block; stamped like a queued command (block start).
- **State snapshot for `saveState()`**: after every render/idle that changed a saved value, the token holder
  publishes the whole `CoreState` into a seqlock (single writer, many readers, payload in atomic words).
  `saveState()` reads it (retrying while a write is in progress, never blocking the writer) and encodes it on the
  calling thread. A `StateChanged` event tells the consumer to schedule a save (F-7).
- **`loadState()`**: decodes and validates the blob on the calling thread (`decodeState`; empty or corrupt
  blobs become the first-run state, corrupt ones with the notice), publishes the decoded `CoreState` into a
  latest-wins mailbox (seqlock + sequence number), then calls `idle()`. The token holder applies it at the next
  frame boundary (or immediately in `idle()`), ordered against queued commands by sequence number. Until it is
  applied, `saveState()` returns the pending loaded state, so `loadState` → `saveState` round-trips without
  audio. Returns false only for a corrupt blob.
- **`prepare()`**: acquires the token (spinning is allowed: audio is stopped), applies inputs that were still
  pending, resets the timeline (host sample 0, frame 0), releases all keys, resets every signal-path state,
  sets Expression to 127 and the CC64 state to 0, re-derives the engine parameters and sets every smoother to
  its target. Queued commands stay queued.
- **Construction** allocates everything (queues, lists, organ buffers) and calls `prepare()`.

Platform duties: poll events on one thread and forward them to the bridge (and, in the plugin, to the host);
call `idle()` on that timer; post `ConfigurePlatform` right after constructing (`value` = 1 standalone/web, 0
plugin) and before the first `loadState`; post `ReleaseMidiKeys` when a MIDI input disappears and
`ReleaseKeyboardKeys` when the editor closes.

## 5. Event timing (R-E1)

- The host-sample counter starts at 0 at `prepare()`. Frame boundary j is host sample
  `B_j = ceil(j * 13 * fs / 5000)` (64-bit integers, fs rounded to integer Hz). The voice path applies it at
  voice sample `4 * B_j`.
- Every input becomes a timestamped item in one pending list ordered by (position, arrival): a MIDI message at
  `blockStart + sampleOffset` (`midi()` is called before `render()` of that block), a queued command or a state
  load at the start of the block in which `render()` first reads it, a `postFromAudio` command at the start of
  the next block, a test command (`TestAccess::postAt`) at its explicit position.
- `render()` splits its block at frame boundaries. At boundary B_j, in this order: (1) apply every item with
  position <= B_j (MIDI notes change key holds; CCs/program changes and commands change the panel model;
  loads replace the state); (2) re-derive `EngineParams` if anything changed; (3) on a Dual → Single change
  release every lower-manual key; (4) apply forced test key states; (5) latch the key states and compute the
  triggers; (6) `Organ::frame()` (tune, Single → Dual lower reset, latched keys, every stage's `onFrame`).
- The result is independent of block size (1 … 8192; 0 is a no-op; larger blocks than the prepared maximum
  are processed in internal chunks of 32 host / 128 voice samples).
- MIDI parsing (R-M2) happens in `midi()` with state kept across calls: running status, SysEx of any length
  skipped (any status byte ends it), realtime bytes F8–FF ignored anywhere, system common F1–F6 cancel running
  status and their data bytes are skipped, stray data bytes are ignored.
- Note routing (R-M1): a note-off (or note-on velocity 0) of notes 36–96 releases its channel's hold on
  whichever manual holds the key, regardless of routing. Other channel messages: in Dual mode the lower
  receive channel routes to the lower manual; otherwise the message is accepted if the upper channel is ALL or
  equal; notes outside 36–96 are ignored. Accepted CCs and program changes go to
  `PanelModel::applyControlChange(cc, value, routedManual)` / `applyProgramChange(program)` (S6).
- Key holds (R-E3): one hold per (source, key) on one manual; a repeated note-on from a source that already
  holds the key (on either manual) is ignored. Sources 0–15 = MIDI channels 1–16, 16 = computer keyboard
  (always the upper manual).

## 6. Command catalogue

`Command` (64-byte POD): `type`, `source`, `param`, `textLen`, `value`, `value2`, `seq` (set by `post`),
`payload` (48 bytes: raw text or one `NamedRegistration`). Commands are applied in order at a frame boundary
(§5). "Events" lists what the core emits; every `ParamChanged` is emitted only for an actual change.

| Type | Fields | Effect | Events |
| --- | --- | --- | --- |
| `SetParam` | `param`, `value`, `source` = Panel / Host / Test | Clamps to the param's range (Zoom: 0 or 50–200 step 10; WindowScale 0 or 500–2000) and writes it. A registration field sets EDITED (R-P2). A receive-channel change releases all MIDI holds on both manuals. | `ParamChanged`, `EditedChanged` |
| `GestureBegin` / `GestureEnd` | `param` | Forwarded (host gesture of a panel drag, R-S3). | `GestureBegin` / `GestureEnd` |
| `ResetTrim` | `param` (a trim) | Trim → default. | `ParamChanged` |
| `ResetAllTrims` | — | All six trims → defaults. | `ParamChanged` ×n |
| `KeyboardNote` | `value` = MIDI note, `value2` = 1 on / 0 off | Computer-keyboard hold (source 17, upper manual); notes outside 36–96 ignored. | — |
| `KeyboardFootswitch` | — | Toggles RF (source Keyboard), sets EDITED. | `ParamChanged`, `EditedChanged` |
| `ReleaseKeyboardKeys` | — | Releases every computer-keyboard hold. | — |
| `ReleaseMidiKeys` | — | Releases every MIDI hold on both manuals (input disappeared, R-M1). | — |
| `SelectSlot` | `value` = 1–64, `source` | F-3: slot → panel state + name, CLEAN, current slot. `source` Host: no-op if it is the current slot (§4.6); otherwise (Panel, MIDI PC) the current slot reloads. | `ParamChanged` (source Slot) per changed field, `PanelName`, `CurrentSlot`, `EditedChanged` |
| `SelectPrevSlot` / `SelectNextSlot` | — | ◀ / ▶ with wrap 1 ↔ 64, then as `SelectSlot`. | as above |
| `Store` | — | F-4: panel state + name → current slot, CLEAN. | `SlotName`, `EditedChanged`, `Notice` StoredTo |
| `StoreHere` | `value` = slot | F-4 "Store here": → that slot, which becomes current, CLEAN. | `SlotName`, `CurrentSlot`, `EditedChanged`, `Notice` |
| `RenameSlot` | `value` = slot, `payload.text` (raw UTF-8, ≤ 48 bytes) | §4.3 normalisation in the core; slot name; also the panel name if it is the current slot. Never sets EDITED. | `SlotName`, `PanelName` |
| `CopySlot` | `value` = from, `value2` = to | §5.4 row drag: registration + name copied; panel state and current slot unchanged; from == to does nothing. | `SlotName` |
| `LoadRegistration` | `payload.reg` | F-5 `.vtx3`: panel state + name, EDITED, current slot unchanged. | `ParamChanged` (source File), `PanelName`, `EditedChanged` |
| `LoadBankBegin` / `LoadBankPart` / `LoadBankCommit` | Part: `value` = slot, `payload.reg` | F-5 `.vtx3bank`, staged: Begin clears the staging area, 64 Parts fill it, Commit replaces all 64 slots atomically if every part arrived (otherwise nothing). Panel state, current slot and EDITED unchanged. Post all 66 in sequence (retry a failed `post`). | `SlotName` per changed slot |
| `ResetState` | `value` = 1 with notice | First-run state (R-D4). | changes, `Notice` StateReset |
| `RequestSnapshot` | `value` = token (echoed in `SnapshotBegin` / `SnapshotEnd`; 0 = none) | Emits the complete state. | `SnapshotBegin`, `ParamChanged` ×47 (source Snapshot), `EditedChanged`, `CurrentSlot`, `PanelName`, `SlotName` ×64, `SnapshotEnd` |
| `ConfigurePlatform` | `value` = KeyboardPlay first-run default | Sets the first-run default (§4.4); if the state is still the untouched first-run state, also sets KeyboardPlay. | `ParamChanged` |

A bank load is a staged sequence of ordinary commands rather than a large command or a second mailbox: it
keeps one ordered channel, fixed 64-byte commands, and atomic replacement at Commit (~4.3 KB through the
queue). Raw names travel as at most 48 bytes because a 12-character result never needs more (each character
consumes 1–4 bytes, invalid bytes one each, §4.3); the bridge truncates before posting.

## 7. Event catalogue

`Event` (64-byte POD): `type`, `source`, `param`, `textLen`, `value`, `value2`, `text[48]`.

| Type | Fields | Meaning |
| --- | --- | --- |
| `ParamChanged` | `param`, `value`, `source` | One per actual change, from any source (R-S1). The plugin reports it to the host unless `source` is Host (R-S3). `source` Snapshot inside a snapshot burst. |
| `EditedChanged` | `value` 1/0 | EDITED / CLEAN changed. |
| `CurrentSlot` | `value` | Current slot changed (host program = slot − 1). |
| `SlotName` | `value` = slot, `text` | A slot's name **or registration** changed (also host program names). `text[0, textLen)` is the name; `text[16, 46)` carries the slot's 30 registration fields (`panel::readSlotEvent`), so the bridge mirrors the bank for exports. |
| `PanelName` | `text` | The panel-state name changed. |
| `Notice` | `value` = `NoticeKind` (1 StoredTo, 2 StateReset), `value2` = slot | Core notices; texts from `text::noticeText`. |
| `StateChanged` | — | A value saved in state changed (at most one per render/idle): schedule a save. |
| `GestureBegin` / `GestureEnd` | `param` | Forwarded panel drag gestures. |
| `SnapshotBegin` / `SnapshotEnd` | `value` = the `RequestSnapshot` token | Brackets a complete-state burst. |
| `EventsLost` | — | The event queue overflowed; post `RequestSnapshot`. |

Sources: `Panel`, `Host`, `Midi` (CC), `Keyboard` (footswitch), `Slot` (slot selection by any means),
`File`, `State` (load/reset/prepare), `Snapshot`, `Platform`, `Test`.

## 8. Parameters

`vtx3::Param` enumerates all 47 values; `paramInfo(p)` gives key, legend, range, default, step, kind and
whether it is saved. The first 30 are the registration fields in §4.1 order, the first 32 the host parameters in
§4.6 order (host parameter index = `index(param)`).

| Index | Params | Bridge keys (= host IDs for 0–31) | Range (stored integers) |
| --- | --- | --- | --- |
| 0–8 | U1–U9 (16′ … 1′) | `u_16 u_513 u_8 u_4 u_223 u_2 u_135 u_113 u_1` | 0–8 |
| 9 | US | `u_sel` | 0 DRAWBAR, 1 I, 2 II, 3 III |
| 10–19 | L1–L9, LS | `l_16` … `l_1`, `l_sel` | as upper |
| 20–29 | P4 P3 PV PD KC OD BA TR RO RF | `perc_4 perc_223 perc_vol perc_decay click overdrive bass treble rot_on rot_fast` | 0–1 / 0–127 |
| 30–31 | Volume, Tune | `g_volume g_tune` | 0–127 |
| 32 | Expression (not saved) | `expression` | 0–127 |
| 33–34 | UpperChannel, LowerChannel | `ch_upper ch_lower` | 0 = ALL, 1–16 / 1–16 |
| 35–39 | Mode, RotaryOutput, KeyboardPlay, Zoom, WindowScale | `mode rot_stereo kbd_play zoom window_scale` | 0 Single/1 Dual; 0 Mono/1 Stereo; 0/1; 0 Fit or 50–200 step 10; 0 unset or 500–2000 (window scale in per mille) |
| 40–45 | trims | `trim_slow_low trim_slow_high trim_depth_low trim_depth_high trim_am trim_law` | 20–200 (0.01 Hz), 20–200, 0–200 (%), 0–200, 0–100 (%), 20–40 (0.1 dB/step) |
| 46 | TopFilters (R-E4a) | `top_filters` | 0 Original / 1 Gentle |

## 9. Signal chain and stage contract

`Organ` (organ.cpp, frozen) owns the stages and runs, per internal chunk of h ≤ 32 host / 4h voice samples:

```
ToneGenerator ─ 97 tones ─┬─ upper: HarpBuses → FixedFilterBank → [TopSplit] → FootageSummers → ManualMixer → M_upper
                          └─ lower (Dual only): the same stages              → M_lower
Percussion(P_upper 4', P_upper 2 2/3') → PERC        KeyClick → CLICK
X = ((M_upper + M_lower) + PERC) + CLICK   (glue, in this order; M_lower = 0 in Single mode)
Overdrive(X) → Y → ToneControl(Y) → T → Decimator(T) → rotary input (host rate)
Rotary → out[L,R], wet_low[L,R], wet_high[L,R] → OutputStage → output node[L,R] (V) and float L/R
```

TopSplit replaces the filtered bus 5 of 5⅓′ and 2⅔′ while "Top filters" is on Gentle (R-E4a) and does nothing
otherwise.

Rates: voice path 4 f_s up to and including the tone-control output; decimator, rotary, output at f_s.
Buffers: `ToneBlock t[97][128]`, `BusBlock b[45][128]` (index `footage*5 + bus-1`), `FootageBlock p[9][128]`,
plain `double[n]` lines (blocks.h). Numbers are `double` throughout.

Every stage derives from `StageBase` (receives the probe) and follows these rules (blocks.h):

1. `prepare(rate)` may allocate and computes rate-dependent coefficients (with `dmath` only).
2. `reset(const EngineParams&[, manual])` zeroes signal state and sets every smoother to its target
   (called from `Instrument::prepare()`; for the lower manual also on Single → Dual).
3. `onFrame(const EngineParams&[, manual], const FrameCtx&)` is called at **every** frame boundary before the
   frame's first sample: compare with the previous values, start ramps (`LinearRamp::setTarget(target,
   rampSamples(rate))`), set 1-pole targets, step PD/switches/RF/trims, react to `ctx.anyKeyTrigger` /
   `ctx.keyDownTrigger`.
4. `process(..., n, const FrameCtx&)` handles 1…128 voice (or 1…32 host) samples, never spanning a frame
   boundary. Everything is sample-sequential; nothing may depend on how a frame is split into calls (no
   per-call coefficient updates: update coefficients per sample or at fixed sample counts from the frame
   boundary). Add `ctx.denorm` (+1e−20 even frames, −1e−20 odd) to every recursive state update.
5. No allocation, locks, logging or exceptions outside `prepare()`. No platform transcendental functions:
   `dmath::` only (the lint enforces it).
6. Report state points with `VTX3_TRACE(probe_, Point::X, idx, value)` once per sample, and keep the public
   getters (`drawbarGain`, `gate`, `envelope`, `gateOpen`, `potResistance`, `bassDb`, `rate`, `delay`, ...)
   current: they back `TestAccess::value()`.

Interfaces (final; see the headers): `FixedFilterBank::process(const BusBlock& in, BusBlock& out, n, ctx)`;
`FootageSummers::process(const BusBlock& filtered, FootageBlock& p, n, ctx)`;
`ManualMixer::process(const FootageBlock& p, double* m, n, ctx)`; `Percussion::process(p4, p223, perc, n, ctx)`;
`KeyClick::process(click, n, ctx)`; `Overdrive::process(x, y, n, ctx)`; `ToneControl::process(y, t, n, ctx)`;
`Decimator::process(voice[4n], host[n], n, ctx)` + `latencySamples()`; `Rotary::process(in, RotaryIo, n, ctx)`;
`OutputStage::process(out[2], node[2], L, R, n, ctx)` (L and R always valid; mono hosts get L).

Shared utilities: `smoothers.h` — `rampSamples(rate)` = round(0.005 rate); `LinearRamp` (k-th sample after
`setTarget` = start + Δ·k/N, the N-th exactly the target; a new target restarts from the current value);
`OnePole` (exact discretisation a = 1 − e^(−1/(τ·rate)), snaps within 1e−6, adds the denormal offset);
`denormFor(frame)`. `EngineParams::get(Param)` returns the stored integers (e.g. `drawbarLawDb()` = trim/10).

Delivered by the foundation:

- **Tone generator (R-E2).** Exact 32.32 fixed-point counters of master-clock cycles per top-octave divider;
  ripple dividers toggle on the parent's falling edge at the same instant; every edge band-limited with a cubic
  B-spline BLEP (sinc⁴ response). Tone outputs are delayed by 2 voice samples (the BLEP look-ahead). In-band
  droop of the band-limiting: −0.11 dB at 8.4 kHz, −0.6 dB at 20 kHz (48 kHz host); measured aliases ≈ −96 dB.
  Tones are ±1 (top tones offset to zero mean if `kTosDuty` ≠ 0.5).
- **Key scan (R-E3)** and **buses (R-E4)**: `bus = 0.25 × Σ count·tone` over the latched keys, summed in
  ascending tone order; a folded and an unfolded key on the same tone count 2.

## 10. Test interface (`core/include/vtx3/test_access.h`, test builds only)

`vtx3::test::TestAccess ta(instrument);` — all calls between renders, on the rendering thread.

| Point | Rate | Index | Inject |
| --- | --- | --- | --- |
| `Tone` | voice | tone 0–96 | |
| `Bus`, `FilterOut` | voice | manual·45 + footage·5 + bus−1 | yes |
| `POut` | voice | manual·9 + footage | |
| `ManualOut` | voice | manual (M) | |
| `Perc`, `Click` | voice | 0 | |
| `MixerX` (= overdrive input) | voice | 0 | yes |
| `OverdriveOut` (= tone-control input) | voice | 0 | yes |
| `ToneOut` | voice | 0 | |
| `RotaryIn` | host | 0 | yes |
| `WetLow`, `WetHigh`, `RotaryOut` (`out`), `OutputNode` | host | channel 0 L / 1 R | |
| `DrawbarGain` · `SelectorGate` | voice | manual·9 + footage · manual·4 + selector | |
| `PercVolumeGain` `PercEnvelope` `ClickGain` `ClickGate` `BassDb` `TrebleDb` `OverdriveRp` | voice | 0 | |
| `VolumeGain` `ExpressionGain` `RotaryMix` | host | 0 | |
| `RotorRate` `RotorPhase` · `BbdDelay` | host | rotor 0 low / 1 high · rotor·2 + channel | |

- `capture(point, idx, capacity)` / `captureAll(point, capacity)`: allocates now; records every sample of that
  point from the next render on (signal points: the samples flowing downstream, after any injection; state
  points: the values the stage traces); stops at capacity. `captured(point, idx)` returns the samples.
- `inject(point, idx, samples)`: replaces the signal from the next sample of that point on; 0 after the end,
  until `clearInjections()`. In Single mode the lower manual is not rendered: its points report silence.
- `value(point, idx)`: the stage getter for state points, the last sample for signal points.
- Timing/keys: `hostPosition()`, `framesApplied()`, `frameBoundary(j)`, `hostRate()`, `voiceRate()`,
  `keyLatched(m, k)`, `keyDown(m, k)`, `anyKeyTriggers()`, `keyDownTriggers()`, `lastAnyKeyTriggerFrame()`,
  `lastKeyDownTriggerFrame()`, `forceKeys(m, mask, frame)` / `releaseForcedKeys(m, frame)` (latched state
  overrides from frame j on), `postAt(command, position)`, `renderDiscard(n, block)`.
- State scan (AC-E14.1): `forEachState(f)` calls `f(name, value)` for every floating-point state value of
  every stage (each stage's `forEachState(StateVisitor&)`, test builds only) and the inter-stage buffers.
- Real-time checks (AC-E14.2): `vtx3/rt_check.h` is the only lock/log facility of project code
  (`rt::Mutex`, `rt::LockGuard`, `rt::logMessage`; CTest `rt_lint`); in test builds `render()`, `midi()` and
  `postFromAudio()` open an `rt::RealtimeScope`, inside which locks, logs and (through the test binary's
  operator new / malloc hooks) allocations are counted.
- Helpers (`tests/common/`): `makeTestInstrument(fs, {{Param, value}...})` builds the §13 test registration and
  calls `prepare()` so no ramp runs; `noteOn/noteOff/controlChange/programChange(inst, ..., offset, channel)`;
  `render(inst, n, block)`; `renderStream(inst, timedMidi, total, block, timedCommands)` (absolute positions,
  any block size); `goldenText(stem)`; DSP helpers in `dsp.h` (2^16 FFT, windows, `amplitudeSpectrum`,
  `amplitudeAt`/`phaseAt` over whole periods, `db`, `peak`, `peakToPeak`, `rms`, `sine`, `whiteNoise`,
  `impulse`, `crossings`, `frequencyByCrossings`, `dutyCycle`, `firstAbove`, `sha256Hex`, `sha256Interleaved`).
- "Analytic response" expectations are computed in the test from §7 values, never from engine code.

## 11. Panel model contract (`core/panel/panel_model.h`)

`PanelModel` holds the `CoreState` and is called only by the token holder: `applyCommand` (every command
except the three key commands), `applyControlChange(cc, value, routedManual, sink)`,
`applyProgramChange(program, sink)`, `applyState(state, notice, sink)`, `onPrepare(sink)`. It reports through
`ActionSink`: `event(e)`, `releaseMidiKeys(manualMask)` (effective at the current boundary: CC120/CC123 on the
routed manual, receive-channel changes on both), `releaseKeyboardKeys()`. It bumps `engineVersion()` when
anything the engine reads changes and `savedVersion()` when anything saved changes (drives the snapshot and
`StateChanged`).

Implemented by the foundation: `SetParam` (clamp, change detection, EDITED for registration fields, channel
release), gestures, trim resets, `KeyboardFootswitch`, `ResetState`, `RequestSnapshot`, `ConfigurePlatform`,
`applyState` (diffs into events), `onPrepare`. Filled by the Panel slice: slot selection/store/rename/copy/file
and bank loads (F-3 … F-5, §4.3), the CC/program-change table and CC64 footswitch (R-M1), `state_codec.cpp`
(§4.7 blob, first-run state with the embedded default bank), `text.cpp`, `files.cpp`, `bridge.cpp`. The core
CMake embeds `banks/vtx3-default.vtx3bank` (if present at configure time) as
`extern const char vtx3_default_bank_text[]; extern const unsigned long vtx3_default_bank_text_size;` and
defines `VTX3_HAVE_DEFAULT_BANK=1`.

## 12. UI bridge protocol

The Svelte UI never formats or parses values (R-P3) and never decides behaviour: it sends raw intents and
shows what the core sends. `vtx3::Bridge` (core, `bridge.h`) is the only codec; the platform layer moves the
strings.

**Transport.** Every message is one JSON object serialised as a UTF-8 string. Desktop (plugin and standalone,
JUCE `WebBrowserComponent` native integration): UI → native `window.__JUCE__.backend.emitEvent("vtx3", json)`,
native → UI `emitEventIfBrowserIsVisible("vtx3", json)`, the payload being the JSON string. Web: a
page-owned `MessageChannel` port, `postMessage(json)` in both directions; the bridge, `post()` and `pollEvent()`
run on the page's main thread against the same WASM instance whose AudioWorklet thread calls `render()` and
`midi()` (shared memory, `-sAUDIO_WORKLET -sWASM_WORKERS`). `ui/src/bridge.ts` hides the transport.
Messages are processed in order. The core side may wrap several messages as `{"t":"batch","m":[...]}`
(one per 60 Hz tick); the UI must accept both forms. Platform side (`bridge.h`): feed every polled `Event` to
`Bridge::handleEvent()`, then call `Bridge::flush()` once per poll tick (30–60 Hz, R-S3): everything queued
since the last flush goes out through `BridgeHost::sendToUi(std::string_view)` as one message, or as one batch
when there are several. The event path encodes into buffers allocated at construction (no allocation). Messages are only sent while a UI is connected (`uiConnected()` /
`hello` until `uiDisconnected()`).

**Fields** are the bridge keys of §8. Values are always the stored integers. Every `param` object is
`{"value":int,"display":string,"typed":string,"buttons":[string,...]?}`:

- `display`: knobs and drawbars: the R-P3 tooltip `<legend> <v> = <engine value>` (also the host string);
  buttons (`perc_4 perc_223 rot_on rot_fast`): `<legend>: <state>` — `4': on`, `2 2/3': off`,
  `ROTARY ON: off`, `SLOW/FAST: FAST` (legend `SLOW/FAST`, printed `FAST`, §5.2; DECISIONS.md); selectors
  (`u_sel l_sel`): the selected choice name (`II`); trims: the "Shown as" text (`0.70 Hz`); settings: their
  label (`Single`, `Mono`, `on`, `Fit` / `120 %`, `ALL` / `3`); `expression`, `window_scale`: "".
- `typed`: the "v shown and typed" text that pre-fills a type-in field (`7.9`, `+10.2`, `4`, trims `0.70`);
  "" where typing is not offered.
- `buttons` (only `u_sel`, `l_sel`): the four selector-button tooltips in order DRAWBAR, I, II, III
  (`II: selected`; the others `DRAWBAR: off`, `I: off`, `III: off`).

When the drawbar-law trim changes, the core side sends `param` messages for all 18 drawbars (their `display`
changes).

### UI → core

| Message | Meaning |
| --- | --- |
| `{"t":"hello","v":1}` | The UI is ready (page load, editor open). The core answers with `snapshot` (R-S3); the UI shows values only after it. |
| `{"t":"set","field":"u_8","value":4}` | Set a param (drawbar/knob/button/selector, Volume, Tune, settings, trims). Drag values are computed by the UI from the last received `value` with the R-U1 rules; out-of-range values are clamped by the core. `value` must be a JSON integer (a fraction or a string: the message is ignored). |
| `{"t":"gesture","field":"u_8","phase":"begin"\|"end"}` | Drag start / end (host gestures). |
| `{"t":"type","field":"click","text":"12"}` | Typed entry; the core parses (R-U1, §5.5) and sets the value; a non-number changes nothing (the UI then shows the unchanged value = revert). |
| `{"t":"reset_trim","field":"trim_am"}` · `{"t":"reset_all_trims"}` | Service Reset / Reset all. |
| `{"t":"select_slot","slot":5}` · `{"t":"prev_slot"}` · `{"t":"next_slot"}` | F-3 (manager Load selected / double-click; ◀ ▶). |
| `{"t":"store"}` · `{"t":"store_here","slot":9}` | F-4. |
| `{"t":"rename","slot":9,"text":"raw"}` | Rename commit (raw text; the core normalises; lone surrogates count as one U+FFFD character). |
| `{"t":"copy_slot","from":2,"to":9}` | Row drag. |
| `{"t":"import","name":"x.vtx3","data":"<base64>"}` | File bytes from the web file picker or any drop (first file only). `data` is standard base64 (RFC 4648, padding optional). The core replies with a `notice` (`Loaded …`, `Bank loaded from …`, `Not a VTX-3 file: …`; undecodable `data`: `Could not read …`). |
| `{"t":"file_read_error","name":"x.vtx3"}` | **(added by S6/S7)** The browser could not open or read a picked or dropped file (the bytes never reach the core). The core replies with the notice `Could not read ‹file name›` (directory removed, a name over 40 characters shortened in the middle with `…`, §5.4). The UI sends this instead of formatting the notice itself. Desktop native code calls `Bridge::fileReadError(name)` for the same case. |
| `{"t":"open_file"}` | Desktop "Load file…": the native side shows the OS open dialog (Cancel: nothing). |
| `{"t":"export","what":"bank"\|"registration"}` | Exports the state as it is after every message the UI sent before this one. Desktop: `BridgeHost::saveFile` (native save dialog with the §4.5 export name); web: the bridge replies with `download`. |
| `{"t":"key","note":60,"on":true}` | Computer-keyboard note (R-K1: the UI maps keys to notes). |
| `{"t":"footswitch"}` | Computer-keyboard Space (toggles SLOW/FAST). |
| `{"t":"release_keys"}` | Release all computer-keyboard notes (blur, play off, text focus, editor close). |
| `{"t":"devices"}` | Standalone: open the JUCE audio/MIDI device selector. |
| `{"t":"midi_enable","id":"…","enabled":false}` | Web platform only (handled by the page, not the core): Web MIDI input checkbox. |

### core → UI

| Message | Meaning |
| --- | --- |
| `{"t":"snapshot","platform":"standalone"\|"plugin"\|"web","params":{"u_16":{...},... all 47},"edited":false,"slot":1,"panel_name":"INIT","slots":["INIT",... 64],"status":[...],"notice":"…"?}` | The complete state; sent after `hello`, after a resync and whenever the UI (re)connects. `notice` carries a notice raised while no UI was connected (shown for 4 s). |
| `{"t":"param","field":"u_8","value":4,"display":"…","typed":"…","buttons":[...]?,"source":"panel"\|"host"\|"midi"\|"keyboard"\|"slot"\|"file"\|"state"\|"platform"\|"test"}` | One param changed. |
| `{"t":"edited","value":true}` | EDITED dot. |
| `{"t":"slot","slot":4}` | Current slot. |
| `{"t":"slot_name","slot":4,"name":"GOSPEL"}` · `{"t":"panel_name","name":"GOSPEL"}` | Names (already normalised; may be empty). `slot_name` is sent when a slot's name changes. |
| `{"t":"notice","text":"Stored to 3"}` | A notice (4 s; the UI shows it in the manager while the manager is open, else in the registration bar, §5.3). File names are already shortened. |
| `{"t":"status","items":[{"kind":"not_saved"\|"no_audio"\|"save_failed","text":"…"}]}` | The complete list of active status messages in §5.3 priority order (empty list: none). The Settings status line shows the `save_failed` text. |
| `{"t":"download","name":"VTX-3 bank.vtx3bank","text":"…"}` | Web export: the UI triggers a download. |
| `{"t":"midi_inputs","available":true,"inputs":[{"id":"…","name":"…","enabled":true}]}` | Web platform only (sent by the page): the Settings device section; `available:false` → "MIDI not available — use the computer keyboard." |

Mapping to the core: `set` → `SetParam` (source Panel); `gesture` → `GestureBegin/End`; `type` →
`text::parseTyped` + `SetParam`; slot messages → the slot commands; `rename` → `Command::rename` (UTF-8,
first 48 bytes); `import` → `files::parse` + `LoadRegistration` or the bank sequence; `key` → `KeyboardNote`;
`footswitch` → `KeyboardFootswitch`; `release_keys` → `ReleaseKeyboardKeys`; `hello` and `export` →
`RequestSnapshot` with a token (`value`), answered on the `SnapshotEnd` carrying it: `hello` with the
`snapshot` message, `export` by writing the file from the bridge's mirror of the state (the bank is mirrored
from the registration fields every `SlotName` event carries, §7). A command the queue refuses is kept and
re-posted, in order, by the next `flush()`. Events map back as `param` (`ParamChanged`), `edited`, `slot`,
`slot_name`, `panel_name`, `notice` (`text::noticeText`), and a snapshot burst requested for the UI (or by
the platform itself, token 0) becomes one `snapshot`. `StateChanged`, gestures and `EventsLost` are not sent
to the UI (the bridge resyncs with `RequestSnapshot` on `EventsLost`).
