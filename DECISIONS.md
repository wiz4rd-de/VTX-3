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

- Decimator design (R-E1, §14 latitude): one linear-phase FIR at the voice rate, a Kaiser-windowed
  quarter-band low-pass (ideal response sin(pi k/4)/(pi k), every 4th tap exactly 0) with its cutoff at f_s/2, the
  midpoint of f_pass and f_s - f_pass, designed in `prepare()` with dmath only (Bessel I0 by its power series,
  sin(pi k/4) exact). Design stop band 100 dB (10 dB beyond R-E1); the length is Kaiser's estimate rounded up
  to N = 8 D + 1, so the group delay is exactly D host samples (host sample i is the FIR output at voice sample
  4 i) and `latencySamples()` = D. N / D: 281 / 35 at 44.1 kHz (and every rate below), 161 / 20 at 48 kHz,
  49 / 6 at 88.2 and 96 kHz, 41 / 5 at 176.4 and 192 kHz. Measured through the instrument at 44.1,
  48, 88.2, 96, 176.4, 192 kHz and every 3.7 kHz in between: passband deviation <= 0.0002 dB (limit 0.1 dB),
  stop band <= -99.5 dB (limit -90 dB). The dot product uses four partial sums in a fixed order. Spec: R-E1,
  §14.
- Overdrive solver (R-E10, §14 latitude): Newton's method per voice sample, no extra oversampling. With
  u = v_d / (n V_T) the R-E10 equations reduce to n V_T u + 2 I_s (R_p + 1 MOhm) sinh(u) = (1 MOhm / R_i) |X|;
  the left side is increasing and convex, Newton starts from the smaller of two upper bounds
  (s / (n V_T + 2 I_s (R_p + 1 MOhm)), and L = asinh(s / (2 I_s (R_p + 1 MOhm))) improved by one Newton step
  that needs no exponential because sinh(L) and cosh(L) are known) and decreases monotonically onto the root
  (stop after a step <= 1e-8 u; quadratic convergence leaves rounding-level error; about 3 steps of one expm1
  each); then |Y| = rho s + (1 - rho) n V_T u with
  rho = R_p / (R_p + 1 MOhm), sign opposite to X, hard clip +-4.5 V. The start depends only on (X, R_p), so
  the stage is a pure function of its input and R_p (no history, bit-identical regardless of block split).
  X = 0 gives 0 without solving. R_p ramps (shared `LinearRamp`, round(0.005 x 4 f_s) voice samples). Measured:
  transfer curve within 5e-15 relative of an independent Newton solution; aliases after decimation (OD 127,
  1 kHz, 0.5 V) -94 dB at 48 kHz and -105 dB at 44.1 kHz (limit -60 dB): the diode curve's harmonics fall below
  -100 dB above the 50th, so 4 f_s needs no further oversampling. Spec: R-E10, AC-E10.1, AC-E10.2, §14.
- AC-E10.2 is also run at 44.1 kHz: at the test-registration rate of 48 kHz the voice rate is a multiple of
  1 kHz, so every alias of a 1 kHz harmonic lands on a harmonic and cannot be seen; at 44.1 kHz the aliases fall
  between the harmonics. Spec: AC-E10.2, §13 preamble.
- Tone control (R-E10): direct form I first-order sections, bass then treble. During a BA/TR ramp the shelf
  coefficients are recomputed on every voice sample from the ramped dB value (§14 coefficient-update
  granularity); the pre-warping term tan(w_m T/2) is fixed per rate. A shelf at exactly 0 dB that is not ramping
  is bypassed (output = input bit for bit) once its state has settled (|x1 - y1| <= 1e-12 V; at `reset()`
  immediately); while bypassed its state tracks the input, so leaving the bypass starts from the state of a
  unity filter. This realises "at 64 each shelf is exactly unity (bypassed)" without a step at the end of a
  ramp to 64. Measured at 96 kHz: flat 0 dB at 64; within 0.0055 dB of the analytic shelves at 0 / 127
  (limit 0.3 dB). Spec: R-E10, AC-E10.3, §14.
- Output stage (R-E12): node = out x (v x e^2) with the smoothed v = volume/127 and e = expression/127 (both
  `LinearRamp`, round(0.005 f_s) host samples); engine output = clamp(node x 0.5, -1, 1) in double, then
  converted to float. Spec: R-E12.
- Engine B stages add the frame's anti-denormal offset (`ctx.denorm`) to every recursive state update; the FIR
  decimator, the overdrive and the output stage are not recursive. Spec: R-E14.
- BBD model (R-E11, §14 latitude): a fractional delay line read with 4-point (cubic) Lagrange interpolation at
  d x f_s samples, d = 256 / (f_c (1 + m x depth x tri)) evaluated per host sample (write first, then read).
  The left and right delay lines of a rotor are fed the same signal (the shared input filters), so they are one
  buffer with two read taps (identical to two lines). Buffers are sized in `prepare()` for the longest delay
  (tri = -1 at 200 % depth: 8.05 ms); reads are clamped to that length. No noise, distortion or clock bleed.
  Measured with impulse trains: every delay within 0.002 ms of the formula (limit 0.05 ms) at depth 0, 100 and
  200 %. Spec: R-E11, AC-E11.2, §14.
- Rotary filters (R-E11, §14 latitude): bilinear transform pre-warped at each section's f0 / fc (2-pole
  low-passes in the standard w0^2 / (s^2 + s w0/Q + w0^2) form, the 1-pole high-pass s / (s + wc)), direct
  form I in double. Largest deviation from the analytic cascades over the AC-E11.3 bands: wet_low 0.11 dB,
  wet_high 0.98 dB at 48 kHz (1.27 dB at 44.1 kHz, 0.23 dB at 96 kHz; limit 1.5 dB) - the bilinear
  compression of the three low-passes near 4.5 kHz towards 6 kHz. Spec: R-E11, AC-E11.3, §14.
- Rotor LFO and rates (R-E11): per host sample n the 1-pole rate state is advanced first (shared `OnePole`,
  exact discretisation, snapping within 1e-6 Hz), tri is taken from phi_n, then phi_{n+1} = phi_n + v_n / f_s
  (wrapped by one subtraction). The phase, rate and delay traces report the values used at sample n. RF sets
  the rate targets at the frame boundary; the slow-rate trims change the SLOW targets there (the rate then
  follows with its time constant); depth and AM trims and the Mono/Stereo setting step at the frame boundary.
  Spec: R-E11, R-E1.
- ROTARY ON (R-E11): `out = (1 - r) in + r rot` per channel, computed as `in` exactly while r = 0 (settled
  off) so both channels carry the input bit for bit; Mono copies the left result to the right channel, while
  the right paths (wet_low / wet_high channel 1 at the probes) keep running. Spec: R-E11, AC-E11.5, AC-E11.6.
- Engine B test methods (§13 "analytic response"): transfer functions (AC-E10.3, AC-E11.3) use one period of
  white noise repeated past the 1 s pre-roll and the ratio of the 2^16-point FFTs of one output and input period
  (exact for an LTI path in steady state). BBD delays (AC-E11.2, AC-E11.6) are the energy centroid of each
  impulse's wet response minus the energy centroid of the path's analytic filters, computed in the test as
  int tau_g |H|^2 / int |H|^2. The AM envelope (AC-E11.4, AC-E11.6) is taken from the half-cycle peaks of the
  2 kHz carrier (parabolic interpolation): Hilbert or I/Q estimators are biased by the Doppler shift of the
  moving delay; the true envelope at AM 0 varies by 0.6 % (the post filters seen at 2 kHz +- 2 %). Spec: §13.
- Measured cost of the Engine B stages alone (overdrive at OD 127 on a 2 V signal, tone at BA 80 / TR 50,
  decimator, rotary on FAST Stereo, output; 48 kHz; no bench harness exists yet, so measured with a temporary
  stage loop on an Apple M4 Max): 2.2 % of real time natively (overdrive 1.8 %, decimator 0.19 %,
  rotary 0.12 %, tone 0.10 %, output 0.01 %), 2.5 % under WASM (Node 24). Spec: §9.1.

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

## UI

## Plugin and standalone

## Web build

## CI, licences, benchmarks

## Spec conflicts

## Retuned (D) constants
