# VCX3 decisions

Every choice the spec leaves open (§14), every gap filled under the KICKOFF rule, every conflict between spec parts, and
every retuned (D) constant. Each entry: **what**, **why**, **spec section**. Append to your own section only.

## Toolchain and pinned versions

- Branch: all work is committed on `develop/vcx3`; `main` is left for the owner to merge into (owner git rule: never
  commit on the default branch). Spec: KICKOFF "Setup".
- JUCE 9.0.5 (tag `9.0.5`, commit `d60b7a78030661574a615b586d9325ba7a7fa7dd`), latest 9.x release tag on 2026-11-11, as
  git submodule `third_party/JUCE`, unmodified. Spec: R-L2.
- Catch2 v3.9.1. Spec: §14.
- emsdk / emcc 6.0.13 (the WASM goldens of AC-E1.3 depend on this pin). Spec: §14, §15.2.
- Catch2 v3.9.1 is fetched by CMake `FetchContent` (git tag `v3.9.1`, shallow) at configure time; nothing is
  vendored. Spec: §14.
- Build: CMake >= 3.25 with Ninja; `CMAKE_BUILD_TYPE` defaults to Release (the engine tests render seconds of
  audio). `VCX3_BUILD_TESTS` defaults ON, `VCX3_BUILD_PLUGIN` and `VCX3_BUILD_WEB` OFF; the plugin option adds
  `third_party/JUCE` (EXCLUDE_FROM_ALL) and `plugin/` only when it exists. Spec: §14, §15.1.
- Core sources are globbed (`file(GLOB ... CONFIGURE_DEPENDS)` over `core/organ`, `core/panel`, `core/src`; tests
  over `tests/{engine,panel,common}`; golden data over `tests/golden/*.txt`, embedded into the test binary) so
  parallel slices add files without editing CMake. Spec: §14 (build latitude).
- Determinism flags (R-E14) are applied to `vcx3_core`, `vcx3_core_test` and the test binary itself:
  `-ffp-contract=off -fno-fast-math -fno-unsafe-math-optimizations -fno-associative-math -fno-reciprocal-math
  -fno-finite-math-only -fsigned-zeros`, MSVC `/fp:precise`; 32-bit x86 (not Emscripten) also gets
  `-msse2 -mfpmath=sse`. The test binary needs them because test inputs (generators, hashes) must be identical
  natively and under WASM: without them Apple clang fused `a + b*c` in a test generator into an FMA and the
  native/WASM inputs differed. Spec: R-E14.
- WASM test build: the same `vcx3_tests` sources with emcc 6.0.13, linked with `-sNODERAWFS=1
  -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=256MB -sSTACK_SIZE=8MB`; test code
  and Catch2 (only) use native Wasm exceptions in the legacy encoding (`-fwasm-exceptions
  -sWASM_LEGACY_EXCEPTIONS=1`, supported by Node 22+), the core is compiled like the web build's core.
  `tests/run_wasm_tests.sh` runs it under Node in parallel shards with `--order lex` (Catch2 v3 defaults to a
  random order per process, which made independent shards overlap). Locally Node is emsdk's bundled 24.19;
  §13 names Node 22 for CI. Spec: §13, §15.2.
- Determinism lint: a CTest (`tests/check_determinism.cmake`) fails on platform math calls other than
  sqrt/fabs/floor/ceil/trunc/fmod and on `long double` under `core/` (dmath itself excluded). Spec: R-E14.

## Engine (core/organ)

- Deterministic math (R-E14): `core/organ/dmath.{h,cpp}` implements exp, exp2, expm1, pow10, log, log2,
  log10, log1p, pow, sin, cos, tan, sincos, atan, atan2, asin, acos, sinh, cosh, tanh, asinh, round, lround,
  ldexp from + - * / and the correctly rounded sqrt/fabs/floor/ceil/trunc/fmod plus exact IEEE bit
  manipulation (exponent extraction, powers of two). Methods: Cody-Waite reduction with split constants
  (ln 2 in 32+53 bits, pi/2 in 33-bit chunks), Taylor kernels on the reduced intervals, double-double
  log and exp for pow. Measured error vs. libm <= 2.2 ulp (tests bound it at 1e-15 relative, 2e-15 for pow,
  tan, atan2, asin, acos). sin/cos/tan are accurate for |x| < 2^19 pi/2; larger arguments reduce with lower
  accuracy (the engine never uses them). Spec: R-E14, §14.
- Tone generation method (R-E2, §14 latitude): every top-octave divider is an exact integer counter of
  master-clock cycles in 32.32 fixed point, advanced per voice sample by delta = round(f_clk / f_voice x 2^32)
  (relative frequency error < 2e-11). Edge times follow exactly from the counters (sub-sample offset =
  remainder / delta, a correctly rounded division of exact integers). The ÷2 stages are a ripple counter
  toggled at the parent's falling-edge instant. Each edge is band-limited by a cubic B-spline BLEP (the step
  convolved with the centred cubic B-spline, closed-form piecewise polynomial residual over 4 samples, a sinc^4
  response); this needs 2 samples of look-ahead, so tone outputs are delayed by 2 voice samples (inside the
  voice path; not part of the reported latency, which is the decimator's group delay per R-E1). With the
  voice path at 4 f_s every alias must come from above f_voice - 20 kHz, where sinc^4 is below -72 dB: measured
  worst alias -96 dB for tones 36 and 96 at 44.1 and 48 kHz (limit -70 dB). In-band droop: -0.11 dB at
  8.4 kHz, -0.6 dB at 20 kHz (48 kHz host). Tone values are +-1 with no overshoot. The tone output is pinned by
  a golden SHA-256 (native = WASM). Spec: R-E2, AC-E2.4.
- Start state (R-E2): at prepare() each top counter starts at 0 (start of its high phase) and all divider
  stages are high; for internal samples before 0 the tones are taken as high. A tune change sets a new delta
  from the frame boundary on; the counters (phases) are kept. Spec: R-E2.
- Float precision: double throughout the voice path and the host-rate path; float only for the engine output.
  Spec: §14.
- Internal processing: chunks of at most 128 voice / 32 host samples, never spanning a frame boundary;
  stages process arrays (`ToneBlock`, `BusBlock`, `FootageBlock`) and keep everything sample-sequential so
  results are block-size independent. Spec: R-E1, §14.
- Bus summation (R-E4): per bus a list of (tone, count) over the latched keys, rebuilt when the latched set
  changes, summed in ascending tone order and scaled by A_S once: bus = 0.25 x sum(count x tone). count = 2
  where a folded and an unfolded key select the same tone on one bus. Spec: R-E4.
- Key holds (R-E3): one hold per (source, key), on one manual. A note-on from a source that already holds the
  key on either manual is ignored (also after a routing change), so the hold is released by that source's
  first note-off wherever it is. This is the simplest reading of "each source holds a given key at most once".
  Spec: R-E3, R-M1, §8.
- In Single mode the lower manual is not rendered; test builds report silence at its probe points. On Single
  -> Dual the lower buses, filters, summers and mixer are reset (filters/summers to zero, smoothers to target).
  Spec: R-E13.
- Test-interface injection replaces the signal at the point (the engine's own signal is discarded), then
  capture records what flows downstream; after the injected samples run out the point carries 0 until
  cleared. Spec: §9.4.
- Smoothers (R-E1, shared `core/organ/smoothers.h`): `LinearRamp` returns start + delta*k/N on the k-th sample
  after the frame boundary and exactly the target on the N-th (N = round(0.005 x rate)); `OnePole` uses the
  exact discretisation a = 1 - e^(-1/(tau x rate)) and snaps to the target within 1e-6. A settled 1-pole
  (value == target) is not updated, so the R-E14 anti-denormal offset is not added after snapping: R-E11/AC-E11.5
  ("both channels carry the input exactly") and the bit-identical presets of AC-E7.2 need exact settled
  values; before snapping the offset is added on every update. Spec: R-E1, R-E14.
- "No tone above tone 96 exists" (AC-E2.2) is checked on the tone set itself: the generator has exactly 97
  outputs and the test interface has no tone index 97. Spec: R-E2.

## Engine output stages (decimator, overdrive, tone, rotary, output)

## Panel model, MIDI, text, files, state

- Command / Event / StateBlob (latitude, §14): `Command` and `Event` are 64-byte PODs (type, source, param,
  value, value2, a sequence number and a 48-byte payload holding raw text or one NamedRegistration).
  `StateBlob` is a POD with a 64 KiB capacity and a size; a far-future blob longer than that is unreadable
  (reset). `CoreState` holds the bank, panel state, current slot, EDITED and the 16 global params (Volume ..
  trims, Expression included but never saved). All 46 values are `vcx3::Param`s with one table (key, legend,
  range, default, step, kind, saved). Spec: §9.4, §4.
- Special encodings: UpperChannel 0 = ALL; Zoom 0 = Fit, else 50..200 in steps of 10; WindowScale (the last
  desktop window scale, §4.4) in per mille, 0 = no window opened yet, else 500..2000; trims as integer
  multiples of their step. Spec: §4.2, §4.4.
- Queues: command SPSC queue of 1024, event SPSC queue of 4096, pending-input list of 4096, audio-thread MIDI
  staging list of 4096. Overflow: `post` returns false (the producer retries); a full staging list drops MIDI
  messages; a full event queue drops events and delivers `EventsLost` in its reserved last slot, after which the
  consumer requests a snapshot. Spec: §9.4, §14.
- Threading (§9.4, §14 "how state is snapshotted"): an atomic ownership token; only its holder touches the
  panel model, key holds and pending inputs. `render()` try-acquires it (never waits). The saved state is
  published into a seqlock after every change batch; `saveState()` reads and encodes it on the caller's
  thread. `loadState()` decodes on the caller's thread into a latest-wins mailbox, ordered against queued
  commands by a global sequence number; until applied, `saveState()` returns the pending loaded state.
- Two public methods added to the §9.4 API: `idle()`, because commands posted and states loaded while no audio
  runs (plugin before prepareToPlay or with a stopped host, standalone without an audio device, the web page
  before the first gesture) must still take effect and appear in `saveState()`; it applies pending input only
  when the audio thread is not rendering (never since prepare(), or no render() for 500 ms). And
  `postFromAudio()`, because host parameter automation arrives on the audio thread (processBlock) while
  `post()` has exactly one producer (the message thread); it stamps the change with the next block's start as
  R-E1 requires. Spec: §9.4, R-E1.
- Event timing (R-E1): one pending list ordered by (position, arrival) for MIDI (block start + offset),
  commands and loads (block start at first read), audio-thread commands (next block start) and test commands
  (explicit position); everything applies at the first frame boundary at or after its position, in order:
  inputs, parameter refresh, Dual -> Single lower release, forced keys, latch, organ frame. `prepare()`
  applies inputs still pending (their timeline ends) before resetting. Spec: R-E1, R-E14.
- MIDI stream (R-M2): parser state persists across `midi()` calls; F8..FF ignored anywhere; F0 starts SysEx,
  skipped until F7 or any other status byte; F1..F6 cancel running status and their data bytes (F1 1, F2 2,
  F3 1, others 0) are skipped; data bytes without a running status are ignored; an incomplete message is
  dropped by a new status byte. Spec: R-M2.
- Note routing (R-M1): note-offs (including note-on velocity 0) bypass the routing and release that channel's
  hold wherever it is; other messages follow the Dual lower-channel rule, then the upper rule; CCs and program
  changes reach the panel model with the manual they route to (for CC120/CC123). Spec: R-M1.
- Bank loads travel as a staged sequence of ordinary commands (`LoadBankBegin`, 64 x `LoadBankPart`,
  `LoadBankCommit`), applied atomically at Commit, rather than as a ~3 KB command or a separate mailbox: one
  ordered channel, fixed-size commands, no extra API. Spec: F-5, §14.
- Raw rename text travels as at most 48 bytes (the first 48 always determine the 12-character result: every
  character, valid or an invalid byte, consumes 1..4 bytes); normalisation happens in the core. Spec: §4.3.
- The plugin's first-run default of KeyboardPlay (§4.4: off in the plugin, on elsewhere) is set by a
  `ConfigurePlatform` command posted right after construction; it also changes KeyboardPlay while the state
  is still the untouched first-run state. Spec: §4.4, AC-K2.2.
- UI bridge protocol (docs/ARCHITECTURE.md §12): JSON objects as UTF-8 strings over the JUCE event `vcx3` on
  desktop and the AudioWorklet port on the web; raw intents in, values + display strings out; the snapshot is
  produced from the core's snapshot event burst so it is ordered with every other change. Spec: §9.4, R-P3,
  R-S3, §14.
- CONFLICT: the rotary speed button. §5.2 (a rule table) names it the "SLOW/FAST button"; the R-P3 example shows
  `SPEED: FAST`. Rule over example (KICKOFF), and the legend of a button is its printed text (§2): the core's
  button strings are `SLOW/FAST: SLOW` / `SLOW/FAST: FAST`. Host value strings of `rot_fast` stay the Choice names
  `SLOW` / `FAST` (R-P3). Spec: §2, §5.2, R-P3.
- Other button strings: `4': on|off`, `2 2/3': on|off` (the printed 4′ / 2⅔′ in the ASCII form of the host names),
  `ROTARY ON: on|off`; selector buttons `<choice>: selected` / `<choice>: off`; the `display` of `u_sel`/`l_sel`
  is the selected choice name. Spec: R-P3, §12.
- R-P3 numbers are exact where the formula is rational: knob v = round(100 v / 127) tenths, Tune
  round((v − 64) × 125 / 16) tenths, drawbar dB = −law × (8 − p) tenths, OD round(1000 (127 − OD) / 127) kΩ,
  BA/TR round(120 d / 63) tenths, all in integers with §2 rounding. Volume-type dB (20 log10(v/127)) and the
  percussion τ use `dmath::gainToDb` / `dmath::pow10`, so every build formats identically. τ shows in ms when it
  rounds to under 1000 ms, else in s (no PD value is near 1 s: PD 60 = 971 ms, PD 61 = 1.01 s). Spec: R-P3, R-E14.
- Typed entry (R-U1, §5.5, §4.6 host text): a number is optional blanks, an optional sign and decimal digits with
  an optional point (`7.9`, `.5`, `+10.`; no exponent, no unit); the commit value is computed exactly on the typed
  decimal (digits after the ninth decimal place are ignored; magnitudes ≥ 10^6 saturate, then clamp). Trims are
  typed in their "Shown as" unit without the unit (`1.50`), rounded to the step, then clamped. Host text entry
  also accepts `ON`/`OFF` and the choice names (any case) or a number for Bool/Choice parameters. Settings have no
  typed entry. Spec: R-U1, §5.5, §4.6.
- Name decoding (§4.3): strict UTF-8 (RFC 3629: overlong forms, surrogates and code points above U+10FFFF are
  invalid). At an invalid sequence its first byte counts as one character and decoding resumes at the next byte,
  so every byte of an invalid sequence is one `?`. JSON `\u` escapes of lone surrogates decode to U+FFFD (one
  `?`). Spec: §4.3.
- File-name notices (§5.4): the directory is removed (after the last `/` or `\`); a name of more than 40
  characters becomes its first 20 characters, `…`, its last 19 (40 characters). Characters are counted as in
  §4.3. Spec: §5.4.
- JSON: an in-repo strict RFC 8259 reader/writer (`core/panel/json.{h,cpp}`, no third-party code). Duplicate keys
  are rejected in every object, including the values of unknown keys; nesting deeper than 64 levels is malformed (a
  stack bound; VCX3 files need 3); the whole file must be valid UTF-8; an integer is a number token without `.`,
  `e`, `E` (`-0` reads as 0; huge tokens saturate and fail the range check). A `"vcx3"` key inside a bank's
  registration is an unknown key (ignored). The file type comes from the extension of the base name. Spec: §4.5,
  §14.
- Export names: the reserved-name check compares the whole replaced name (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`,
  `LPT1`–`LPT9`, any case); `COM0` is not reserved. Spec: §4.5.
- State blob (`docs/STATE.md`): magic, u16 version, a u32 prefix length (2827, the size of the version-1 fields),
  the fields, CRC32. Later versions keep the prefix length and append after the prefix. A version-1 blob must end
  exactly after prefix + CRC (extra bytes are corrupt). Out-of-range values read as INIT/default; a name length
  above 12 reads as `INIT`; stored names are normalised; an EDITED byte other than 0/1 reads as CLEAN; a slot
  outside 1–64 as 1. Spec: §4.7, R-D1.
- The default bank is parsed once, on first use, from the embedded `banks/vcx3-default.vcx3bank` (the Instrument
  constructor makes that call); later calls (e.g. `ResetState` on the audio thread) never allocate. A build without
  the file gets an all-INIT bank. Spec: §15.3, R-E14.
- Default bank programming (§15.3; sound quality not gated; every slot has upper 8′ or a preset so key 25 sounds):
  2 JAZZ upper 888000000, perc 2⅔′ fast decay (PD 30), click 50, rotary on slow. 3 GOSPEL 888800008, click 70,
  OD 24, bass/treble +, rotary on fast. 4 ROCK 888800000, OD 90, click 60, bass/treble boost, rotary on slow.
  5 BALLAD 008740000, soft click 15, treble cut, rotary on slow. 6 PERC 008000000 with both percussion switches,
  PV 120, PD 24, rotary off. 7 FULL all nine at 8 with selector III (lower II), OD 40, rotary on fast.
  8 FLUTES 008604000, click 10, treble cut, rotary on slow. 9 REGGAE 608800004, perc 4′ very short (PD 10),
  click 80, bass cut, treble boost, rotary off. Lower manuals carry a matching accompaniment registration.
  Sources: `banks/default/NN-name.json` (each a loadable `.vcx3`); slots without a file are INIT. Spec: §15.3, §14.
- Slot events: `SlotName` is emitted when a slot's name or registration changes (one per changed slot, also for
  host program names) and carries the 30 fields in `text[16, 46)`, so the bridge mirrors the bank exactly for
  exports; `RequestSnapshot.value` is a token echoed by `SnapshotBegin` / `SnapshotEnd`. A STORE of unchanged
  content emits no `SlotName` (still CLEAN and the notice). Spec: R-S1, §4.6, §14.
- Every slot selection (◀ ▶, manager, MIDI program change, host program) reports its field changes with source
  `Slot`, so the plugin reports them to the host (R-S3); `EditedChanged` carries the cause as its source. A
  `.vcx3` load always sets EDITED, even with identical content (R-P2 "loading a .vcx3 file"). A bank load or row
  copy over the current slot leaves the panel state and EDITED as they are (F-5). Spec: F-3, F-5, R-P2, R-S3.
- R-M1 controllers: CCs on any accepted channel (including the Dual lower channel) use the same table; only
  CC120/CC123 use the routed manual, released at the frame boundary at which the message is applied. CC64 and CC1
  are registration changes (EDITED). Messages on no accepted channel (also CC64) are ignored and leave the CC64
  last value alone. Spec: R-M1, R-S2.
- Bridge (`core/panel/bridge.cpp`, ARCHITECTURE §12): messages queued by `handleEvent` go out on `flush()` (one
  per poll tick) as one message or one batch; an export waits for a snapshot round trip so it includes every
  earlier UI command; on the web the bridge itself sends `download` (`BridgeHost::saveFile` is desktop only);
  `sendToUi` takes a `std::string_view` (allocation-free event path); a notice raised while no UI is connected is
  kept (latest only) and sent inside the next `snapshot`; notice and status texts are cut at 2048 bytes; `set`
  needs a JSON integer; the file notices (`Loaded`, `Bank loaded from`, `Not a VCX3 file`, `Could not read`)
  come from the bridge, which parses imports. Spec: §5.3, §5.4, R-S3, §14.
- `{"t":"file_read_error","name":…}` (UI → core, added on the orchestrator's request): the browser could not read
  a picked or dropped file; the core raises "Could not read ‹file name›" with the §5.4 shortening, so no notice
  text is formatted in the UI. Desktop code calls `Bridge::fileReadError`. Spec: §5.4, R-P3 ("one set of
  functions in the core").
- AC-S1.1's plugin-side host path is left as a hook: `tests/panel/test_p_sync_hook.h` defines the seed-1 field
  values, the expected state blob and the expected event counts for the S10 processor test; the core part (Host
  commands through `postFromAudio`) is tested in `test_p_sync.cpp`. AC-D6.1 passes with the current engine
  (stubbed stages included), so it carries no `[needs-engine]` tag. Spec: §13.4, §13.3.
- Foundation edit: `tests/run_wasm_tests.sh` writes `build-wasm/package.json` = `{"type":"commonjs"}` after the
  build, because the root `package.json` (UI slice) declares `"type": "module"`, which made Node load the emitted
  CommonJS test runner as an ES module. Spec: §13.

## UI

## Plugin and standalone

## Web build

## CI, licences, benchmarks

## Spec conflicts

## Retuned (D) constants
