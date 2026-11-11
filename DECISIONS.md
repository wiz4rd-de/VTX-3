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
- Filter A discretisation (R-E5, §14 latitude): the network's exact transfer function is H(s) = 1 / (1 + b1 s
  + b2 s^2 + b3 s^3) with b1 = (R1 + R2) C3 + R0 C3 + R0 C1, b2 = R1 R2 C2 C3 (1 + R0/R1) + R0 C1 (R1 + R2) C3,
  b3 = R0 C1 R1 R2 C2 C3 (R0 = 39 kOhm; the R0/R1 terms are the loading of node a by R1; C2 is bootstrapped
  by the unity follower). It is discretised at the voice rate by impulse invariance: in prepare() the real pole
  is found by safeguarded Newton (bracketed, bisection fallback), the cubic is deflated to the remaining pair,
  the residues give H(z) = T sum r_k / (1 - e^{p_k T} z^-1), realised in parallel form as one real-pole section
  plus one transposed-direct-form-II biquad (all coefficient maths in `core/organ/a_design.cpp` with explicit
  complex formulas and dmath only). Why: the filters are third-order low-passes with a Q ~ 2.4-3.2 pole pair
  (peaks up to +4.8 dB), relative degree 3, so the impulse response starts at 0 and aliasing at 4 f_s is
  ~1e-3 of the response; plain bilinear fails near 16 kHz on the steep upper filters (-0.61 to -0.83 dB at
  44.1 kHz host for F6*, F7, F8', F9*, F10) and pre-warping per section only fixes the pole frequencies, not
  the slope. Measured (AC-E5.1, all 45 buses, every 2^16-FFT bin 20 Hz-16 kHz within 60 dB of the maximum):
  worst |error| 0.0037 dB at 44.1 kHz, 0.0026 dB at 48 kHz, 0.0002 dB at 96 kHz. Spec: R-E5, §14.
- Filter B (F8) discretisation (R-E5, §14): the one pole 1 / (1 + s 39k 560p) has its pole matched (z = e^{-T/RC})
  and one zero placed so that the DC gain is 1 and |H| at Nyquist equals the analog |H(j pi f_voice)|
  (H = g (1 + beta z^-1) / (1 - a z^-1)). Measured worst |error| 0.091 dB at 44.1 kHz, 0.077 dB at 48 kHz,
  0.019 dB at 96 kHz (bilinear: 0.20 dB, pre-warped bilinear 0.16 dB, impulse invariance 0.24 dB at 44.1 kHz).
  Spec: R-E5, §14.
- Every recursive state of the fixed filters (the real-pole state, both biquad states, the F8 state) and of the
  summer high-pass adds ctx.denorm on each update. Spec: R-E14.
- Footage summers (R-E6, §14): per footage u = -R_f x (sum over buses 1..5 of filter_out_b x (1/R_in,b)), then
  the coupling high-pass s / (s + G/C_c) by the bilinear transform pre-warped at its corner (exact -3 dB at
  G/C_c; at 10 kHz the deviation from the analog response is < 0.001 dB). Measured (AC-E6.1): gains within
  0.003 dB of R_f/R_in at 10 kHz, phase -178.6 ... -179.8 deg, corners within 0.3 % of the R-E6 table.
  Spec: R-E6, §14.
- Drawbar gains (R-E7, R-E1): g(p) = 10^(-L (8 - p)/20) with dmath::pow10, g(8) = 1 and g(0) = 0 set exactly.
  A drawbar-law trim change re-targets all drawbar gains of both manuals at the frame boundary and they ramp
  over 5 ms like a drawbar move (the trim value itself steps, R-E1; drawbar gains always ramp). The ramp runs
  at the mixer's rate (voice rate: 960 samples at 48 kHz). Spec: R-E1, R-E7, §4.4.
- Mixes (R-E7): D = g0 P16 + g1 P5 1/3 + ... + g8 P1 accumulated in panel order from the first product; the
  presets are plain sums of their footages in panel order from the first selected footage, so a preset is
  bit-identical to D with its footages at 8 (x + 1 * P = x + P and adding 0 * P changes nothing but the sign of
  an exact zero). All four mixes are computed every sample and M = -0.33 x (gate_D D + gate_I I + gate_II II +
  gate_III III), in that order. Spec: R-E7, AC-E7.2.
- Engine A test references (§13 "Analytic response"): `tests/engine/test_a_reference.{h,cpp}` transcribe the
  R-E2, R-E4, R-E5 and R-E6 values from SPEC.md independently of `harp_table.h`/`constants.h` and compute the
  network responses by solving the node equations of the filter A network with complex arithmetic at each
  frequency (not from the engine's polynomial). AC-E5.1 injects one 2^16-sample period of white noise
  repeatedly at all 45 buses (independent filters) and compares FFT(out)/FFT(in) of the steady-state period
  after >= 1 s with the analytic response at every bin. Spec: §13.
- Percussion envelope (R-E8, §14): exact discretisation e <- e x exp(-1/(tau f_voice)) + denorm, with the 128
  factors (PD 0..127) computed in prepare() (dmath::pow10 for the pot law a = (10^(2x) - 1)/99, dmath::exp).
  At an any-key trigger e = 1 from the first voice sample of the trigger frame; PD and the switches step at the
  frame boundary, PV/127 ramps over 5 ms at the voice rate. PERC = ((-0.33 x 5) x PV/127) x e x S_p with the
  switches as factors 0/1. While never triggered, the R-E14 offset keeps e near 1e-18 instead of 0 (PERC
  ~1e-33 V). Measured: time to 1/e 0.1034 s, 1.1237 s, 11.103 s at PD 0, 64, 127 (the formula's values, which
  the spec rounds to 0.103, 1.12, 11.1); AC-E8.2 ratio 5.990. Spec: R-E8, R-E1, R-E14.
- Key click gate (R-E9): a counter of round(0.004 x f_voice) voice samples (706, 768, 1536 at 44.1, 48, 96 kHz)
  is loaded at a key-down trigger only if it is 0 at that frame boundary (closed), and counts down one per
  voice sample; the noise generator advances only on those samples. CLICK = (CLICK_AMP_V x KC/127) x n, the
  KC ramp at the voice rate. CLICK_AMP_V stays at its start value 0.15 V in this slice: its calibration needs
  the decimator and overdrive (slice S8); with the pass-through stubs of those stages the calibration test
  measures 0.297 V p-p. Spec: R-E9, R-E14.
- AC-E9.1 is split: gate/burst length and the averaged spectrum (third-octave bands of 8 averaged Hann-windowed
  2^16 FFTs after 1 s; measured within -1.2 ... +1.3 dB) run by default; the output-node level part is its own
  test tagged `[.calibration]`, hidden from the default run natively and under WASM (Catch2 hidden tag; run it
  with `vcx3_tests "[calibration]"`) until the calibration slice. Spec: R-E9, §13.
- AC-E1.4 for KC and U3 is an Engine A test (the click and mixer stages own these ramps): both traced gains
  reach their target after exactly round(0.005 x 4 f_s) = 960 voice samples at 48 kHz, linear within 1e-12.
  Spec: R-E1.
- Engine A determinism (R-E14): `tests/engine/test_a_determinism.cpp` hashes every fixed-filter output,
  (P) output, both M, PERC, CLICK and X of a Dual render with ramps, crossfades and a law-trim change; the
  hash is identical natively and under WASM. Spec: R-E14.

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

## UI

### Toolchain, bundle, fonts
- **npm pins (exact, no ranges; `package-lock.json` committed):** svelte 5.57.3 (the only runtime dependency, shipped in
  the bundle), vite 8.3.7, @sveltejs/vite-plugin-svelte 7.3.1, vitest 5.1.0, svelte-check 4.7.8, typescript 6.0.3,
  @tsconfig/svelte 5.0.8, @types/node 22.20.5, @playwright/test 1.65.0. Node ≥ 22.12. TypeScript stays on 6.x because
  svelte-check 4.7.8 supports TypeScript 5–6 only; vite 8.3.8 was published on the day of pinning, so 8.3.7 was taken.
  Spec: §14, R-L2.
- **One npm project at the repository root** (`package.json`, lock file); Vite root is `ui/`, output `ui/dist`. Scripts:
  `build` (vite build → `ui/dist`), `test` (Vitest), `check` (svelte-check with `--fail-on-warnings`),
  `test:contrast`, `ui:harness`, `ui:screenshots`. `npm run web` is left to the web-build slice. Spec: §15.1, §15.2.
- **Bundle:** `base: './'` (relative asset paths, so JUCE's resource provider and Vite serve the same files),
  `assetsInlineLimit: 0` (fonts stay files), no module-preload polyfill, one JS and one CSS chunk. No raster files and no
  `data:image/` URIs exist anywhere in `ui/` (AC-SC3). The Vite config already sends COOP/COEP on `vite` and
  `vite preview` with port 5173 strict, ready for `npm run web`. Spec: §9.4, §9.5, §15.2.
- **Fonts:** the latin subsets `barlow-condensed-latin-500-normal.woff2`, `barlow-condensed-latin-600-normal.woff2` and
  `oswald-latin-500-normal.woff2` were copied unmodified from @fontsource/barlow-condensed 5.3.0 and @fontsource/oswald
  5.3.0 (SIL OFL 1.1, the packages' licence files are `ui/src/fonts/OFL-*.txt`). The packages themselves are not
  dependencies. The latin subsets carry no vulgar fractions, so footages (5⅓′, 2⅔′ …) are composed as whole number +
  superscript/subscript with U+2044, and ◀ ▶ are drawn as SVG triangles. Spec: §11, R-L2.
- **Theme:** `ui/src/theme.css` holds exactly the 16 §11 tokens (a Vitest test compares them). Shading (chrome rims, wood
  grain, cap bevels, dimming) uses gradients between tokens and black/white at reduced opacity; no other colours.
  Spec: §11.

### Layout and look (§14 visual latitude)
- Wood end cheeks 16 px wide over the full height, with a deterministic vector grain; the black panel starts at
  y = 58 below the registration bar, which is drawn in `--overlay` with a thin border (the "addition" strip). Thin rules
  separate the sections. Knob rows at y = 172 and 330; two-column sections place columns at 24 % / 76 % of the box width.
  Drawbar slot at y = 96, caps 40 px high; position p moves the cap 30·p px (240 px travel); the shaft shows the numbers
  1…p, p next to the slot. Selector buttons at y = 405, 72 px apart. LEDs are 8 × 4 px inside the top of the button.
  Spec: §5.2, §11.
- **Gap:** §5.2 names no section headers except UPPER/LOWER. A printed `PERCUSSION` header was added to the Percussion box
  because its VOLUME knob is otherwise indistinguishable from the master VOLUME. It is artwork only (no state, no
  control). Spec: §5.2, KICKOFF "When something is unclear".
- Scale: `transform: scale(s)` of the 1400 × 480 canvas, centred with the letterbox in `--body`; desktop
  s = clamp(fit, 0.5, 2); web s = clamp(min(fit, zoom/100 or 2 for Fit), 0.5, 2), and the page scrolls below 50 %.
  Overlays are a second 1400 × 480 layer with the same transform, so the 900 × 420 box sits at (250, 30) logical px over
  a full-window dimmer. Spec: §5.1, §4.4.
- Before the first snapshot only the empty panel artwork renders (no controls, no text), so no value shows before the
  core has sent its state. Spec: R-S3.
- Tooltip: 350 ms hover delay, immediate while dragging, anchored above the control, `--legend` on `--tooltip`, text
  exactly as received from the core. Spec: R-P3, §14.

### Names, roles, Tab order (R-U3)
- **Conflict:** §5.2 calls the speed button "SLOW/FAST button", the R-P3 example shows `SPEED: FAST`. By KICKOFF the
  §5.2 table (a rule) wins over the example, so the button's printed legend and ARIA name are `SLOW/FAST`; its tooltip
  is whatever string the core sends. Likewise the percussion buttons print and are named `4′` and `2⅔′` (§5.2 text,
  U+2032 prime and U+2154). Drawbar and knob ARIA names are the §4.6 display names (`Upper 16'`, `Percussion volume`).
  Bar buttons: `◀`, `▶`, `STORE`, `MANAGER`, `SETTINGS`; the slot button's name is its text (`12 GOSPEL`). Spec: §2
  "Legend", §5.2, R-P3, R-U3.
- Knobs and drawbars are `role="slider"` (value text = the core's tooltip string); toggles are buttons with
  `aria-pressed`; selector buttons are `role="radio"` buttons inside a `radiogroup` named `Upper selector` /
  `Lower selector`, each in the Tab order (every control receives focus once, AC-U3.1). DOM order is generated from the
  same section model as the Tab-order list (`ui/src/tabOrder.ts`), so no positive tabindex exists. Spec: R-U3.
- Every control and overlay element carries a stable `data-testid` (`ctl-<param>`, `ctl-u_sel_2`, `bar-store`,
  `manager-row-9`, `trim-input-trim_law`, …) for the Playwright suites; nothing test-only is in production code.
- Every button, select and checkbox carries an explicit `tabindex="0"`: macOS WebKit (WKWebView of the desktop build,
  and Safari) by default lets Tab reach only text fields and explicitly tabbable elements, which would skip every
  button. Spec: R-U3.
- Overlays: focus moves into the overlay (the manager list first); the overlay handles Tab / Shift+Tab itself, in
  reading order, wrapping at the ends; focus returns to the previously focused element on close. A click (not pointer-down) on the dimmer closes, so
  the whole click lands on the dimmer and reaches no control beneath. Spec: R-U3, §5.4, §5.5.

### Pointer and keyboard details (R-U1, R-U1a, R-K2, R-U2)
- Drags compute `start + trunc(distance / px-per-unit)` from the last base point; pressing or releasing Ctrl/Cmd mid-drag
  re-bases at the current position so the value does not jump. Distances are CSS px ÷ current scale. Spec: R-U1.
- Wheel: a line- or page-mode event is one notch; pixel-mode deltas accumulate per control and give one notch per 100
  CSS px, keeping the remainder; reversing direction restarts the accumulation. The wheel delta is not divided by the
  canvas scale (it is not a pointer distance; one hardware notch stays one notch at every zoom). Shift+wheel delivered
  as horizontal scrolling counts. Ctrl+wheel (trackpad pinch) over a knob or drawbar is consumed but changes nothing.
  Spec: R-U1.
- The store is never written optimistically. Relative changes (wheel, arrow keys, Service Up/Down) that arrive faster
  than the core's echo stack on the last value sent (`ui/src/inflight.ts`); an echo of an unrelated value (e.g. a CC)
  wins. Unchanged values are not sent. Spec: R-S3, R-P2.
- Typed entry: double-click opens a field pre-filled with the core's "v shown and typed" text; Enter or leaving the
  field sends the raw text to the core (which parses, rounds, clamps or ignores it, R-P3); Esc reverts. Service fields
  likewise send raw text; Up/Down send ±1 step; Esc in a Service field closes the overlay without committing.
  Spec: R-U1, §5.5, R-P3 ("parsing is one set of functions in the core").
- With Ctrl, Cmd/Meta or Alt held, no map key acts (including M/F9 and the octave keys); key-ups always release.
  Notes above 96 are held silently so their key-up does nothing. Shortcuts and the overlay-closing Esc are suspended
  while a text field is focused (Option+letter types characters on macOS; Esc there reverts the field). Alt shortcuts act
  on auto-repeat. A focused checkbox (Web MIDI inputs) toggles with Enter, because Space is the footswitch while play is
  on. Spec: R-K2, R-U2.
- Keyboard play off → all held keys released, triggered both by M/F9 and by the store seeing the setting turn off.
  `pagehide` stands in for "the editor closes" (the native side releases computer-keyboard notes as well, F-7).
  Spec: R-K2.

### Manager, notices, files (§5.3, §5.4, F-5)
- The list is `role="grid"` with one row per slot (`aria-selected`, `aria-current` on the current slot) and
  `aria-activedescendant`, so the rename field may sit in a grid cell. Pointer-down selects a row; a move of 4 logical
  px starts a row drag (pointer events with capture, not HTML5 drag and drop, which would mix with file drops); the list
  auto-scrolls near its edges; the drop target is outlined. Spec: §5.4.
- Rename sends the raw text with no `maxlength` (a UTF-16 limit would cut `é😀abcdefghijklm` wrongly); the core
  normalises. Enter, leaving the cell or closing the overlay commits; Esc reverts and keeps the manager open.
- Notices and status messages are shown verbatim as the core sends them (the core shortens file names, `text.h`). One
  notice exists at a time and renders in the manager while it is open, otherwise in the bar; status messages show in the
  bar only when no notice shows, in §5.3 order; the Settings status line shows the "Could not save state" status.
- File drops: only the first file; ignored before the web start gesture; the manager opens first. The file's bytes go to
  the core (`import`, base64); a file over 1 MiB is sent truncated to 1 MiB + 1 byte so the core rejects it with its own
  notice without the UI parsing anything. Web Load file… uses a file input (Cancel fires nothing); web exports arrive as
  a `download` message whose text the UI saves.
- Web MIDI device names longer than 40 characters are shortened in the middle; the full name is the checkbox's ARIA
  name and the label's tooltip. With Web MIDI available but no inputs the section shows its heading and no rows.
  Spec: §5.5, §8.

### Bridge (docs/ARCHITECTURE.md §12)
- `ui/src/bridge.ts` holds the `Transport` interface (`send(json)`, `listen(handler)`), `JuceTransport` (desktop:
  `window.__JUCE__.backend.emitEvent("vcx3", json)` / listener on `"vcx3"`) and `PortTransport` (web:
  `port.postMessage(json)` both ways), and the `Bridge`, which implements every UI action as one §12 message and writes
  the store only from decoded messages. `ui/src/protocol.ts` is the only module that knows message shapes; it accepts
  JSON strings or parsed objects and `{"t":"batch","m":[...]}`, and drops malformed messages. Messages other than
  `snapshot` (and the page's `midi_inputs`) are ignored until the first snapshot. Spec: R-S3, §9.4.
- Web MIDI (`midi_inputs` in, `midi_enable` out) travels over the same transport; the page answers it, so the port the
  page hands to the UI must reach both the page and the worklet (e.g. a MessageChannel the page forwards).
- **Web page seam (not in §12):** `ui/src/main.ts` mounts the desktop UI when `window.__JUCE__` exists; otherwise it runs
  the §5.6 environment checks and then imports the page's engine module `vcx3-web.js` (served next to `index.html`,
  i.e. built into `ui/public/` by the web slice), whose `loadEngine()` resolves to `{ port, services: { start() } }`
  (`start` runs on the dismissing gesture: resume audio, request Web MIDI). A missing module or a rejected
  `loadEngine()` shows the WebAssembly problem screen; a rejection with `WebProblem` shows its own text.
- Bulk releases (blur, play off, text focus, page hide) send one `release_keys` when computer-keyboard keys are held;
  single key-ups send `key … on:false` with the note stored at key-down.
- **Gap:** §12 has no message for a file the page could not read (the bytes never reach the core). The UI then shows
  the notice "Could not read ‹file name›" itself, with the same 40-character middle shortening. Spec: §5.4.
- Type-in fields pre-fill with the core's `typed` text; Service fields show `display` (`0.70 Hz`) and switch to `typed`
  (`0.70`) while focused.

### Web start card and problem screens (§5.6)
- The card covers the window; it is dismissed by a click (the full pointer-down/up/click sequence is swallowed) or by a
  key-down, whose key-up is swallowed too. Esc does not dismiss it: browsers do not count Esc as a user activation, so
  audio could not start from it. LEDs stay dark until the gesture.
- Problem texts (UI replaced): not cross-origin isolated → "VCX3 needs to be opened from http://localhost:5173
  (cross-origin isolation is off). Start it with npm run web."; no AudioWorklet → "VCX3 needs a browser with AudioWorklet
  support. Open it in current Chrome or Edge, or in Safari 17 or later."; engine/WASM load failure → "VCX3 could not load
  its audio engine (WebAssembly). Run web/build.sh, then start the page again with npm run web."

### Tests
- Vitest (`ui/test/*.test.ts`, Node environment): AC-K1.1 and AC-K2.1 against `keyboard.ts`, AC-U2.1 shortcut mapping,
  R-U1 pointer/wheel/key laws incl. the AC-U1.1 numbers, the R-U3 Tab-order model, §5.1 scale rule, §5.2 geometry,
  store/bridge behaviour through a test-only fake core (`ui/test/fake/`), and the AC-U3.1 contrast check.
- `ui/scripts/contrast.mjs` (WCAG 2 relative-luminance ratio, parses `theme.css`): `--legend` on `--overlay` 12.95:1,
  `--legend` on `--tooltip` 15.76:1. Runs as `npm run test:contrast` and inside Vitest.
- `ui/test/harness/` (own Vite config, port 5174) mounts the real UI sources against the fake core for screenshots
  (`npm run ui:screenshots <dir-outside-the-repo>`); it is not part of `ui/dist`.

## Plugin and standalone

## Web build

### Toolchain and build
- **Pins:** emsdk / emcc 6.0.13 (locally `source ~/emsdk/emsdk_env.sh`; `web/build.sh` refuses any other emcc version),
  Playwright 1.65.0 with its Chromium revision 1254 (158.0.8127.18) and WebKit revision 2388
  (`npx playwright install chromium webkit`), axe-core 4.14.0 (MPL-2.0, test only, released 2026-10-05). Node ≥ 22.12
  as for the UI. Spec: §14, R-L2.
- **`web/build.sh`** (macOS, Linux): `emcmake cmake -DVCX3_BUILD_WEB=ON -DVCX3_BUILD_TESTS=OFF` in `build-wasm-web/`
  (Ninja when present), `cmake --build --target vcx3_web -j 8` (`JOBS`, `EMSDK`, `BUILD_DIR` override), then copies the
  page module. Outputs, all in `ui/public/` (gitignored): `vcx3-core.js` + `vcx3-core.wasm` (emscripten,
  `web/worklet.cpp` + the release `vcx3_core`) and `vcx3-web.js`, `vcx3-web-engine.js`, `vcx3-web-store.js`,
  `vcx3-web-midi.js` (`web/page/`, plain ES modules with JSDoc types checked by `npm run check:web`; no bundling step).
  Spec: §15.2.
- **Flags:** compile `-O3 -msimd128 -sWASM_WORKERS` plus the R-E14 determinism flags for the core and the glue (shared
  memory needs atomics and bulk memory in every object file, so `web/CMakeLists.txt` adds `-msimd128 -sWASM_WORKERS`
  to `vcx3_core` in the web build tree only); link `-sAUDIO_WORKLET -sWASM_WORKERS -sENVIRONMENT=web -sMODULARIZE
  -sEXPORT_ES6 -sEXPORT_NAME=createVcx3Core -sINITIAL_MEMORY=64MB -sALLOW_MEMORY_GROWTH=0 -sSTACK_SIZE=1MB`. Fixed
  memory because the audio thread holds views into it. No `-mrelaxed-simd`, no resampler. Spec: §15.2, R-E14, R-E1.

### Threads, bridge, transport
- **The core lives on the page's main thread.** Emscripten Wasm Audio Worklets instantiate the module on the main
  thread and share its memory with the audio worklet thread, which matches the core's threading model (§9.4): the main
  thread holds the producer, consumer and host roles (constructs the `Instrument` at the context's rate with maxBlock
  128, posts `ConfigurePlatform` 1, `loadState`, `saveState`, runs `vcx3::Bridge` with `Platform::Web`, calls
  `idle()` and drains `pollEvent()` into the bridge at 60 Hz); the audio thread only calls `midi()` and `render()` once
  per 128-frame quantum. JSON encoding and every allocation stay off the audio thread, IndexedDB (main-thread only)
  reads and writes the blob directly, and the UI's `hello` is answered before any audio runs. Spec: §9.4, §14 (UI
  bridge latitude), R-E14.
- **Transport:** the port handed to the UI is one end of a `MessageChannel` owned by the page, not the
  `AudioWorkletNode`'s port (docs/ARCHITECTURE.md §12 names the node's port; §14 leaves the bridge to the
  implementer). The page forwards every UI message to the bridge except `midi_enable`, which it answers itself, and
  sends `midi_inputs`; the messages and their order are the §12 protocol unchanged. Core messages produced in one 60 Hz
  tick go out as one message, or as `{"t":"batch","m":[...]}` when there are several. Spec: §14, R-S3.
- **Before the first gesture** (§5.6): the AudioContext is created at load and stays suspended (suspended explicitly
  if the browser's autoplay policy started it); the audio worklet thread and the "vcx3" node are created while
  suspended. The core runs without audio (`Instrument::idle()` applies every command), so the panel shows the saved
  state; the UI keeps the LEDs dark, swallows the dismissing click or key and ignores early drops. The gesture calls
  `resume()` inside the event and requests Web MIDI. Spec: §5.6, F-1.
- **Sample rate** (R-E1 web): `new AudioContext({latencyHint: 'interactive'})` at the browser's default rate; if that
  is outside 44.1–192 kHz the context is closed and recreated at 48 kHz. Without any AudioContext the core runs at
  48 kHz for the panel. Spec: R-E1.
- **"The context fails to start"** = no AudioContext could be created, the worklet thread or node could not be created,
  `resume()` rejected, or the context is not running 3 s after the gesture. Then the status "No audio output
  available." shows (`Bridge::setStatus(NoAudioOutput)`); it clears when the context runs. The panel, manager,
  Settings and files keep working. Spec: §5.6, §5.3.

### Web MIDI
- **Timing:** each message gets the context frame `round(currentTime × rate) + 128 − round(age × rate / 1000)` (age =
  now − the event's timeStamp; one render quantum of scheduling latency keeps the relative timing), frames never go
  backwards (so a note-off can never overtake its note-on), and it is queued in a 4096-entry lock-free SPSC ring in
  shared memory as pieces of up to 7 bytes. The audio callback reads `AudioWorkletGlobalScope.currentFrame` and passes
  every piece due in the quantum to `Instrument::midi()` with offset = frame − quantum start (late pieces: 0). Without a
  running context nothing renders and `idle()` does not parse MIDI, so messages are not forwarded. Spec: R-E1, R-M2.
- **Inputs:** requested once, after the gesture, with `sysex: false`. Listed: the connected inputs, in the browser's
  order, named by `MIDIInput.name` (the ID when empty). Only unchecked IDs are stored (key `devices`), so an input seen
  for the first time is enabled; stored IDs are kept while their device is unplugged, so re-plugging keeps the choice;
  the key is written at once on every checkbox change. An input that disappears releases all MIDI-held keys
  (`ReleaseMidiKeys`, R-M1). **Gap:** unchecking an input also releases the MIDI-held keys, because its note-offs no
  longer arrive (the simplest reading: unchecking = the input disappears for VCX3). Spec: §4.4, §5.5, R-M1.

### Persistence (R-D3, F-7)
- IndexedDB `vcx3` version 1, object store `state` (out-of-line keys), `current` = the §4.7 blob as a `Uint8Array`
  (copied out of the shared memory), `devices` = array of strings. Opening times out after 5 s (= no IndexedDB).
  A stored `current` that is not binary is handed to the core as a one-byte blob (corrupt → first-run state and the
  notice "State was reset."); one longer than `StateBlob::kCapacity` is cut and fails its CRC the same way.
- **Schedule:** a `StateChanged` event marks a change; the save runs 1 s after the last change, at the latest 5 s
  after the first unsaved one; `visibilitychange` (hidden) and `pagehide` first pump the event queue, then save at once
  if anything is unsaved. Writes call `IDBTransaction.commit()` so a save started in `pagehide` is sent before the page
  goes. Nothing is written before the first change. Spec: F-7.
- **Failures:** without IndexedDB the status "Changes will not be saved in this browser." shows from the first
  snapshot on and nothing is retried. A failing write raises the notice "Could not save state: ‹browser error text›"
  once when saving starts failing (§5.3 lists this notice with "the operating system's or browser's error text") and
  the same status while it keeps failing; the save is retried with the next change or the final save, and a write that
  succeeds clears the status. Spec: F-7, §5.3, §8.

### Serving, test build, checks
- `npm run web` = `node web/serve.mjs`: Vite's JS API with `ui/vite.config.ts`, port 5173 strict, COOP `same-origin` +
  COEP `require-corp` on every response (also public files and `vite preview`). A taken port exits with "VCX3: port
  5173 is already in use. …"; a missing WASM build in `ui/public/` exits with a message naming `web/build.sh`.
  `npm run preview` = `--preview`: serves `ui/dist` and requires it to contain the WASM build (`npm run build` after
  `web/build.sh`). Spec: §15.2.
- **Test build** (SPEC §10): `npm run web -- --test` (Vite mode `test`) serves `web/test/vcx3-web.js` in place of the
  page module (and `/vcx3-test-*.js` from `web/test/`): a `navigator.requestMIDIAccess` double (grant / reject / absent,
  inject, plug, unplug) and an AnalyserNode tap (in the test page only, `AudioNode.prototype.connect` also feeds the
  worklet node's output into an AnalyserNode), then the unchanged production engine. Tests configure it with
  `window.__vcx3TestConfig` from `page.addInitScript`. Nothing from `web/test/` reaches `ui/public` or `ui/dist`;
  `web/check-dist.mjs` (`npm run check:dist`, also AC-SC3) fails on `vcx3-test-*` files or the `__vcx3Test` marker
  there, and on png/jpg/jpeg/gif/webp/bmp files or non-SVG `data:image/` URIs. Spec: §10, AC-SC3.
- **e2e** (`npm run test:e2e` = `npm run build` + `playwright test -c tests/e2e/playwright.config.ts`): Chromium and
  WebKit projects, viewport 1400 × 560 (the canvas at exactly 100 %, so pointer distances are logical px), 4 workers
  (`VCX3_E2E_WORKERS`), web server `npm run web -- --test` (`VCX3_E2E_PREVIEW=1`: the production bundle via
  `npm run preview -- --test`), results in `test-results/`. Expected tooltip strings, canonical files and the Tab order
  are written in `tests/e2e/helpers.ts` from SPEC.md, not from UI or core code. "Silence" is < −100 dBFS: the R-E14
  anti-denormal offset leaves ≈ −306 dBFS. Web MIDI tests also run in WebKit through the double (Safari itself has no
  Web MIDI, §9.2). Spec: §13, §10.
- **AC-SC1 baselines:** Chromium only, stored per project and OS in `tests/e2e/__screenshots__/<project>-<os>/`
  (`toHaveScreenshot`, at most 0.1 % differing pixels, animations off, caret hidden); viewports 700 × 240, 1400 × 480
  and 2800 × 960 give 50 / 100 / 200 % with Fit. §13.4 names Chromium on Linux: the macOS set is committed from this
  machine; the Linux set is generated once on the CI runner (`--update-snapshots`) and committed from there.
  Spec: AC-SC1.

## CI, licences, benchmarks

## Spec conflicts

## Retuned (D) constants
