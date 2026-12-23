# VTX-3 decisions

Every choice the spec leaves open (§14), every gap filled under the KICKOFF rule, every conflict between spec parts, and
every retuned (D) constant. Each entry: **what**, **why**, **spec section**. Append to your own section only.

## Toolchain and pinned versions

- Branch: all work is committed on `develop/vcx3`; `main` is left for the owner to merge into (owner git rule: never
  commit on the default branch). Spec: KICKOFF "Setup".
- AudioPluginsCore v2.0.0 (`cmake/Versions.cmake`) pins JUCE 9.0.7, Catch2 v3.16.1 and pluginval v1.0.4 (since SPEC
  v1.7, "Owner changes"; before, VTX-3 pinned JUCE 9.0.5 as a submodule and Catch2 v3.9.1 itself). Spec: R-L2, §14.
- emsdk / emcc 6.0.13 (the WASM goldens of AC-E1.3 depend on this pin). Spec: §14, §15.2.
- AudioPluginsCore, JUCE and Catch2 are fetched by CMake `FetchContent` (git tags, shallow) into `.cache/deps/` at
  configure time; nothing is vendored. Spec: §14.
- Build: CMake >= 3.25 with Ninja; `CMAKE_BUILD_TYPE` defaults to Release (the engine tests render seconds of
  audio). `VTX3_BUILD_TESTS` defaults ON, `VTX3_BUILD_PLUGIN` and `VTX3_BUILD_WEB` OFF; the plugin option adds
  AudioPluginsCore with JUCE, and `plugin/`. Spec: §14, §15.1.
- Core sources are globbed (`file(GLOB ... CONFIGURE_DEPENDS)` over `core/organ`, `core/panel`, `core/src`; tests
  over `tests/{engine,panel,common}`; golden data over `tests/golden/*.txt`, embedded into the test binary) so
  parallel slices add files without editing CMake. Spec: §14 (build latitude).
- Determinism flags (R-E14) are applied to `vtx3_core`, `vtx3_core_test` and the test binary itself:
  `-ffp-contract=off -fno-fast-math -fno-unsafe-math-optimizations -fno-associative-math -fno-reciprocal-math
  -fno-finite-math-only -fsigned-zeros`, MSVC `/fp:precise`; 32-bit x86 (not Emscripten) also gets
  `-msse2 -mfpmath=sse`. The test binary needs them because test inputs (generators, hashes) must be identical
  natively and under WASM: without them Apple clang fused `a + b*c` in a test generator into an FMA and the
  native/WASM inputs differed. Spec: R-E14.
- WASM test build: the same `vtx3_tests` sources with emcc 6.0.13, linked with `-sNODERAWFS=1
  -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=256MB -sSTACK_SIZE=8MB`; test code
  and Catch2 (only) use native Wasm exceptions in the legacy encoding (`-fwasm-exceptions
  -sWASM_LEGACY_EXCEPTIONS=1`, supported by Node 22+), the core is compiled like the web build's core.
  `tests/run_wasm_tests.sh` runs it under Node in parallel shards with `--order lex` (Catch2 v3 defaults to a
  random order per process, which made independent shards overlap). Locally Node is emsdk's bundled 24.19;
  §13 names Node 22 for CI. Spec: §13, §15.2.
- Determinism lint: a CTest (`tests/check_determinism.cmake`) fails on platform math calls other than
  sqrt/fabs/floor/ceil/trunc/fmod and on `long double` under `core/` (dmath itself excluded). Spec: R-E14.
- **Every pinned version in one list** (S14 final check; the entries that chose them are in the sections named):
  - AudioPluginsCore v2.0.0, tag commit `60fac2fb915e7378dbd7f2b1541ab8f8e62c7231`, and through it JUCE 9.0.7 and
    Catch2 v3.16.1 (this section).
  - emsdk / emcc 6.0.13, emsdk tag commit `35659964bc2762fffec0d257997fb61475f765b7` (this section; "Web build";
    "Workflows").
  - Node.js 22.23.4 in CI and in `docker/Dockerfile` (nodejs.org `node-v22.23.4-linux-x64.tar.xz`,
    SHA-256 `1805bcd35e6815559bd2eb97db438d3fdb0eb3a5e6a977b7c1badca76337e9ce`; `-linux-arm64.tar.xz`,
    SHA-256 `6287aa46b6c375d816e63ae66d024fbbfd70404825aabdfdf898a970871d2f4b`); Node >= 22.12 for local
    builds ("Workflows").
  - npm, exact (`package-lock.json`): svelte 5.57.3 (runtime), vite 8.3.7, @sveltejs/vite-plugin-svelte 7.3.1,
    vitest 5.1.0, svelte-check 4.7.8, typescript 6.0.3, @tsconfig/svelte 5.0.8, @types/node 22.20.5,
    @playwright/test 1.65.0 (Chromium revision 1254, WebKit revision 2388), axe-core 4.14.0 ("UI", "Web build").
  - Fonts copied from @fontsource/barlow-condensed 5.3.0 and @fontsource/oswald 5.3.0 ("UI").
  - WebView2 SDK 1.0.3485.44, SHA-256 `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e`
    ("Plugin and standalone").
  - pluginval v1.0.4, SHA-256 per OS in AudioPluginsCore's `cmake/CoreVersions.cmake` ("Plugin and standalone").
  - GitHub actions by commit SHA: checkout v7.0.1, setup-node v7.1.0, setup-python v7.1.0, cache v6.1.0,
    upload-artifact v7.0.2, ilammy/msvc-dev-cmd v1.13.0 ("Workflows"); Python 3.12 in CI; runners `macos-15`,
    `windows-2022`, `ubuntu-24.04` (GitHub images, not pinnable by digest).
  - Docker: `ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852` (the
    multi-platform index; its `linux/amd64` manifest is
    `sha256:78d4744ead1f5b19b04d0df558ab182a5300903900755e515b2ca4d10eb2044d`) in `docker/Dockerfile`;
    `mcr.microsoft.com/playwright:v1.65.0-noble@sha256:6e3fb709361521eb27161606e6da6d2674e5e89fa16516cb37d6fdd91372273d`
    (index; `linux/amd64` manifest `sha256:bc4fbb329a25287ed23e9216c97063646abdd1bf2da669a9895fa3e2078b2302`) in
    `tests/e2e/linux-docker.sh` ("Web build", "Linux run in Docker (macOS)").
  - Spec: §14, KICKOFF "Setup".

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
  KC ramp at the voice rate. CLICK_AMP_V started at the spec's 0.15 V; its calibration against the output node
  needs the decimator and overdrive, so it was retuned once those stages existed (the RETUNE entry below and
  "Retuned (D) constants"). Spec: R-E9, R-E14.
- AC-E9.1 is split into two tests: gate/burst length and the averaged spectrum (third-octave bands of 8 averaged
  Hann-windowed 2^16 FFTs after 1 s; measured within -1.2 ... +1.3 dB), and the output-node level (tag
  `[calibration]`, `vtx3_tests "[calibration]"`). Both run in the default suite natively and under WASM.
  Spec: R-E9, §13.
- AC-E1.4 for KC and U3 is an Engine A test (the click and mixer stages own these ramps): both traced gains
  reach their target after exactly round(0.005 x 4 f_s) = 960 voice samples at 48 kHz, linear within 1e-12.
  Spec: R-E1.
- Engine A determinism (R-E14): `tests/engine/test_a_determinism.cpp` hashes every fixed-filter output,
  (P) output, both M, PERC, CLICK and X of a Dual render with ramps, crossfades and a law-trim change; the
  hash is identical natively and under WASM. Spec: R-E14.
- RETUNE: `CLICK_AMP_V` (`kClickAmpV`, D) 0.15 V -> 0.271 V. Why: R-E9 / AC-E9.1 require the mean peak-to-peak
  of the first 200 bursts after `prepare()` at the output node (KC 127, OD 0, tone flat, rotary off, volume 127,
  48 kHz, one key-down per 100 ms) to be 0.60 V +- 0.02 V; with 0.15 V it measured 0.3554 V, because the
  overdrive stage (small-signal gain -1.818 at OD 0, compressing as the diodes conduct) and the decimator's
  band limit (the 4 f_s white noise is cut at f_s / 2) change the burst's peak-to-peak. The relation is found by
  injecting the captured X of the 0.15 V run, scaled, at the overdrive input (the chain after X is the real
  engine): 0.270 V -> 0.578 V, 0.280 -> 0.596, 0.282 -> 0.5993, 0.283 -> 0.6011. The precedence rule (KICKOFF,
  preface) asks for the smallest change that passes, so the value is the smallest at 0.001 V resolution whose
  mean, measured by the AC-E9.1 test with the constant in place, is >= 0.580 V: 0.271 V measures 0.580046 V,
  0.270 V measures 0.578285 V (fails). An earlier value, 0.282 V (0.59934 V, the 3-digit value nearest the band
  centre), was superseded in S14 because it was not the smallest change. Only (D) constants change; the
  AC-E9.1 level test runs in the default suite (tag `[calibration]`). The Engine A determinism hash (which
  includes CLICK) and the 16 AC-E1.3 golden hashes were re-pinned to 0.271 V; native arm64, x86_64 under
  Rosetta, WASM and Linux GCC / clang agree. Spec: R-E9, preface (precedence), AC-E9.1.
- Bit-exact speed-ups (S8, §9.1 / AC-N1.1; the benchmark load measured 9.24 % of real time on an Apple M4 Max
  before, 3.86 % after): every change keeps each sample's sequence of IEEE operations, so the rendered bits are
  unchanged (the AC-E1.3 goldens were computed before the changes and still match natively, under WASM, on
  x86_64 and with the vector extensions disabled; the Engine A, Engine B and tone-generator hashes too).
  (1) Fixed filters: run in groups of 8 filters of one kind, interleaved per sample, two buses per vector
  register (`core/organ/simd.h`: GCC/Clang vector extensions, element-wise IEEE operations; MSVC and
  `-DVTX3_NO_VECTOR_EXT` builds use the same loops on scalars). (2) Footage summers: the weighted input sums
  first (a plain loop over the samples), then the nine coupling high-passes interleaved, in vector pairs.
  (3) Tone generator: the top-octave counters jump straight to their next threshold crossing (exact integer
  arithmetic: steps = max(1, ceil((threshold - count) / d))); the naive levels are filled as constant runs
  between edges and written straight into the output rows, which carry 4 spare entries (`ToneBlock`) for the
  BLEP look-ahead instead of a work buffer plus copy; an edge's BLEP residual is computed once and shared by
  the divider stages that toggle at the same instant. (4) Buses: up to four terms per pass over the samples,
  the A_S scaling folded into the last pass (same left-to-right sum); a pass whose counts are all 1 adds the
  tone values without the multiplication (1 x is exact). (5) Overdrive: the Newton solver runs 8 samples in
  lockstep (lanes that converged keep their u; at most 64 steps each), in vector pairs, with dmath::expm1
  and, on 2 < z <= 2^28, dmath::asinh inlined through `core/organ/dmath_kernels.h` (the exp and log kernels
  now shared by dmath.cpp; the inline expm1 is the reduction path alone, equal to dmath::expm1 on [0, 40];
  outside the inline ranges the dmath functions themselves run). `tests/engine/test_s8_optim.cpp` checks the
  inline expm1 and asinh and the batched overdrive against their scalar definitions bit for bit. The determinism lint treats `dmath_kernels.h` as part of dmath. Spec: R-E14, §9.1,
  §14 (internal architecture).
- Cross-platform review for the AC-E1.3 goldens (Linux GCC/Clang x86_64, Windows MSVC x64 vs macOS arm64 and
  WASM), results: no platform transcendental call or `long double` in core (lint); every double -> integer
  conversion is of a bounded value (decimator order, delay-line index, dmath reductions after their range
  checks; rates and tones go through dmath::lround with saturation); `char` is only compared within ASCII
  ranges and UTF-8 is decoded as `unsigned char`; no unordered containers (the one `std::sort` is the JSON
  duplicate-key check, order-insensitive); no unsequenced side effects (only nested calls); rounding is
  dmath::round/lround everywhere; 32-bit x86 is forced to SSE2; hashes and state are explicitly
  little-endian; no uninitialised state is read in the render path. Fixes: (a) the text embedder emitted bytes
  above 0x7F as plain integers into `const char[]`, a narrowing error on every signed-`char` platform (x86,
  Apple arm64, MSVC): it now writes `char(0xNN)`; (b) `.gitattributes` keeps `banks/**` and `tests/golden/**`
  LF on Windows checkouts with `core.autocrlf` (the GitHub Windows runners enable it), so the embedded default
  bank and the golden files are the same bytes on every OS (the golden reader also strips a trailing CR);
  (c) CMake refuses MSVC older than VS 2022 (19.30), whose `/fp:precise` may contract into FMA under AVX2;
  (d) a native test renders the 16 goldens with flush-to-zero / denormals-are-zero set (as hosts and JUCE's
  ScopedNoDenormals do on the audio thread) and gets the same hashes (no subnormal arises, AC-E14.1).
  Verified here: macOS arm64, WASM (Node), an x86_64 build run under Rosetta 2 (SSE2 code generation), and a
  build without vector extensions (the MSVC code path) all produce the committed hashes. Spec: R-E14, AC-E1.3.
- AC-E14.1 state visitor: in test builds every stage has `forEachState(StateVisitor&)` (`core/organ/state_visitor.h`)
  that hands over each floating-point state value: filter, summer, shelf and rotary-filter states and
  coefficients, ramps and 1-pole smoothers (all their members), percussion envelope and decay table, cached
  overdrive terms, rotor rates/phases/delays, both delay-line buffers, the decimator history and taps, the tone
  generator's BLEP history/spill; `Organ::forEachState` also visits the signal buffers between the stages (both
  manuals, rendered or not, about 43 000 values). `TestAccess::forEachState(f)` exposes it. The test plays a
  chord on both manuals with every recursive path in use (and a second registration on the bypass paths), then
  renders 60 s of silence at 44.1/48/96 kHz and scans once per second: no subnormal, no NaN/Inf, and no
  subnormal float in the output. A check of the check injects 1e-310 V at X and finds it. Native only
  (`[native]`), as §13 says. Spec: R-E14, AC-E14.1.
- AC-E14.2 hooks: `core/include/vtx3/rt_check.h` is the one lock/log facility for project code (`rt::Mutex`,
  `rt::LockGuard`, `rt::logMessage`; release builds: std::mutex and a stderr line). In test builds
  render(), midi() and postFromAudio() open an `rt::RealtimeScope` (a process-wide depth counter, lock-free) and
  locks/logs inside it are counted. The test binary replaces every form of global operator new/delete and
  interposes malloc: glibc by symbol interposition forwarding to `__libc_*`, macOS by wrapping the entries of
  the first registered malloc zone (including the version-16 typed-malloc entries and try_free_default, which
  modern macOS uses); Windows has operator new only. A check of the check proves each hook counts inside a
  scope and not outside. The 10 s workload (notes on both manuals, every R-M1 CC, program changes, SysEx,
  running status, host changes through postFromAudio, mode switches every ~1 s, Mono/Stereo and rotary
  changes, slot selection, store, store-here, rename, copy, .vtx3 loads, two 66-command bank loads, snapshots,
  trims, tune, receive channels, ResetState, a loadState) measured 0 allocations, 0 frees, 0 locks, 0 logs; no
  fix was needed. CTest `rt_lint` (`tests/check_rt.cmake`) rejects direct mutexes and console output in core/
  outside rt_check (plugin/ and web/ are not scanned; they should use the same header). Spec: R-E14, AC-E14.2.
- AC-E14.3 is checked beyond the render: after prepare() with a chord held, every engine state value (the
  visitor above, without the inter-stage scratch buffers, which every render writes before reading) is
  bit-identical to a new instance loaded with the same state blob; the save blob is unchanged, expression is
  127, rotor phases 0; the following render with a new chord matches, and the next click burst equals the
  session's first burst bit for bit. Spec: R-E14, AC-E14.3.
- AC-E1.2 full stream (`tests/engine/test_s8_determinism.cpp`): Dual, 150 000 samples at 48 and 44.1 kHz, notes on
  both manuals (on/off inside a frame, velocity-0 note-offs, running status, F8, SysEx, pitch bend), every
  R-M1 CC (CC16-24, 70-78, 80-90, 1, 64 toggles, 7, 11, 120, 123, an unlisted one), program changes 2, 6, 64,
  and commands stamped with absolute positions (`TestAccess::postAt`: mode switches, Mono/Stereo, tune, trims,
  footswitch, store-here, slot selections, a .vtx3 load, MIDI key release). Commands posted through `post()`
  are stamped with the block start (R-E1), so only position-stamped commands can be block-size independent.
  Spec: R-E1, AC-E1.2.
- AC-E1.3 golden set-up: each render starts from a new instance in the first-run state (default bank, Single,
  Mono, volume 100, tune 64, default trims), `SelectSlot` and for the "fast" variant RO 1 and RF 1 posted and
  applied by `idle()` before `prepare(48000)`; the notes are MIDI on channel 1 (upper, receive ALL). Slots 3
  (GOSPEL) and 7 (FULL) store rotary on/fast, so both variants hash the same. `tests/golden/ac_e1_3_hashes.txt`
  holds the 16 hashes. Spec: AC-E1.3, §15.3.

## Engine output stages (decimator, overdrive, tone, rotary, output)

- Decimator design (R-E1, §14 latitude): one linear-phase FIR at the voice rate, a Kaiser-windowed
  low-pass with its cutoff midway between f_pass and f_s/2, designed in `prepare()` with dmath only (Bessel I0 by
  its power series). Until SPEC v1.7 it was a quarter-band filter with its stop band from f_s - f_pass. Design stop band 100 dB (10 dB beyond R-E1); the length is Kaiser's estimate rounded up
  to N = 8 D + 1, so the group delay is exactly D host samples (host sample i is the FIR output at voice sample
  4 i) and `latencySamples()` = D. N / D: 553 / 69 at 44.1 kHz (and every rate below), 313 / 39 at 48 kHz,
  97 / 12 at 88.2 kHz, 89 / 11 at 96 kHz, 73 / 9 at 176.4 and 192 kHz. Measured through the instrument at 44.1,
  48, 88.2, 96, 176.4, 192 kHz and every 3.7 kHz in between: passband deviation <= 0.0002 dB (limit 0.1 dB),
  stop band <= -99.5 dB (limit -90 dB). The dot product uses four partial sums in a fixed order. Spec: R-E1,
  §14.
- Overdrive solver (R-E10, §14 latitude): Newton's method per voice sample, no extra oversampling. With
  u = v_d / (n V_T), alpha = 1 - R_p / 1 MOhm and c = n V_T / alpha, the R-E10 equations (v1.3 pot law)
  reduce to c u + 2 I_s (R_p + 1 MOhm) sinh(u) = (1 MOhm / R_i) |X| = s;
  the left side is increasing and convex, Newton starts from the smaller of two upper bounds
  (s / (c + 2 I_s (R_p + 1 MOhm)), and L = asinh(s / (2 I_s (R_p + 1 MOhm))) improved by one Newton step
  that needs no exponential because sinh(L) and cosh(L) are known) and decreases monotonically onto the root
  (stop after a step <= 1e-8 u; quadratic convergence leaves rounding-level error; about 3 steps of one expm1
  each); then |Y| = rho s + (1 - rho) c u with
  rho = R_p / (R_p + 1 MOhm), sign opposite to X, then the op-amp rail (v1.4: soft, +-4.5 V; before, a hard clip). alpha <= 0 (OD 0 settled: R_p = 1 MOhm)
  skips the solver: |Y| = s, i.e. Y = -2 X bit for bit. At R_p = 0, alpha is exactly 1 and c exactly n V_T, so
  OD 127 renders bit-identically to the pre-v1.3 stage. The start depends only on (X, R_p), so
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
  decimator, rotary on FAST Stereo, output; 48 kHz; measured with a stage loop on an Apple M4 Max before
  `tools/bench` existed; the §9.1 benchmark is under "CI, licences, benchmarks"): 2.2 % of real time natively (overdrive 1.8 %, decimator 0.19 %,
  rotary 0.12 %, tone 0.10 %, output 0.01 %), 2.5 % under WASM (Node 24). Spec: §9.1.

## Panel model, MIDI, text, files, state

- Command / Event / StateBlob (latitude, §14): `Command` and `Event` are 64-byte PODs (type, source, param,
  value, value2, a sequence number and a 48-byte payload holding raw text or one NamedRegistration).
  `StateBlob` is a POD with a 64 KiB capacity and a size; a far-future blob longer than that is unreadable
  (reset). `CoreState` holds the bank, panel state, current slot, EDITED and the 16 global params (Volume ..
  trims, Expression included but never saved). All 46 values are `vtx3::Param`s with one table (key, legend,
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
- UI bridge protocol (docs/ARCHITECTURE.md §12): JSON objects as UTF-8 strings over the JUCE event `vtx3` on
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
  stack bound; VTX-3 files need 3); the whole file must be valid UTF-8; an integer is a number token without `.`,
  `e`, `E` (`-0` reads as 0; huge tokens saturate and fail the range check). A `"vtx3"` key inside a bank's
  registration is an unknown key (ignored). The file type comes from the extension of the base name. Spec: §4.5,
  §14.
- Export names: the reserved-name check compares the whole replaced name (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`,
  `LPT1`–`LPT9`, any case); `COM0` is not reserved. Spec: §4.5.
- State blob (`docs/STATE.md`): magic, u16 version, a u32 prefix length (2827, the size of the version-1 fields),
  the fields, CRC32. Later versions keep the prefix length and append after the prefix. A version-1 blob must end
  exactly after prefix + CRC (extra bytes are corrupt). Out-of-range values read as INIT/default; a name length
  above 12 reads as `INIT`; stored names are normalised; an EDITED byte other than 0/1 reads as CLEAN; a slot
  outside 1–64 as 1. Spec: §4.7, R-D1.
- The default bank is parsed once, on first use, from the embedded `banks/vtx3-default.vtx3bank` (the Instrument
  constructor makes that call); later calls (e.g. `ResetState` on the audio thread) never allocate. A build without
  the file gets an all-INIT bank. Spec: §15.3, R-E14.
- Default bank programming (§15.3; sound quality not gated; every slot has upper 8′ or a preset so key 25 sounds):
  2 JAZZ upper 888000000, perc 2⅔′ fast decay (PD 30), click 50, rotary on slow. 3 GOSPEL 888800008, click 70,
  OD 24, bass/treble +, rotary on fast. 4 ROCK 888800000, OD 90, click 60, bass/treble boost, rotary on slow.
  5 BALLAD 008740000, soft click 15, treble cut, rotary on slow. 6 PERC 008000000 with both percussion switches,
  PV 120, PD 24, rotary off. 7 FULL all nine at 8 with selector III (lower II), OD 40, rotary on fast.
  8 FLUTES 008604000, click 10, treble cut, rotary on slow. 9 REGGAE 608800004, perc 4′ very short (PD 10),
  click 80, bass cut, treble boost, rotary off. Lower manuals carry a matching accompaniment registration.
  Sources: `banks/default/NN-name.json` (each a loadable `.vtx3`); slots without a file are INIT. Spec: §15.3, §14.
- Slot events: `SlotName` is emitted when a slot's name or registration changes (one per changed slot, also for
  host program names) and carries the 30 fields in `text[16, 46)`, so the bridge mirrors the bank exactly for
  exports; `RequestSnapshot.value` is a token echoed by `SnapshotBegin` / `SnapshotEnd`. A STORE of unchanged
  content emits no `SlotName` (still CLEAN and the notice). Spec: R-S1, §4.6, §14.
- Every slot selection (◀ ▶, manager, MIDI program change, host program) reports its field changes with source
  `Slot`, so the plugin reports them to the host (R-S3); `EditedChanged` carries the cause as its source. A
  `.vtx3` load always sets EDITED, even with identical content (R-P2 "loading a .vtx3 file"). A bank load or row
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
  needs a JSON integer; the file notices (`Loaded`, `Bank loaded from`, `Not a VTX-3 file`, `Could not read`)
  come from the bridge, which parses imports. Spec: §5.3, §5.4, R-S3, §14.
- `{"t":"file_read_error","name":…}` (UI → core, added on the orchestrator's request): the browser could not read
  a picked or dropped file; the core raises "Could not read ‹file name›" with the §5.4 shortening, so no notice
  text is formatted in the UI. Desktop code calls `Bridge::fileReadError`. Spec: §5.4, R-P3 ("one set of
  functions in the core").
- AC-S1.1 is shared between the core and the plugin tests: `tests/panel/test_p_sync_hook.h` defines the seed-1
  field values, the expected state blob and the expected event counts; the core part (Host commands through
  `postFromAudio`) is tested in `test_p_sync.cpp`, the host path with the real `AudioProcessor` in
  `tests/plugin/test_pl_sync.cpp`. Spec: §13.4, §13.3.
- Foundation edit: `tests/run_wasm_tests.sh` writes `build-wasm/package.json` = `{"type":"commonjs"}` after the
  build, because the root `package.json` (UI slice) declares `"type": "module"`, which made Node load the emitted
  CommonJS test runner as an ES module. Spec: §13.

## UI

### Toolchain, bundle, fonts
- **npm pins (exact, no ranges; `package-lock.json` committed):** svelte 5.57.3 (the only runtime dependency, shipped in
  the bundle), vite 8.3.7, @sveltejs/vite-plugin-svelte 7.3.1, vitest 5.1.0, svelte-check 4.7.8, typescript 6.0.3,
  @tsconfig/svelte 5.0.8, @types/node 22.20.5, @playwright/test 1.65.0. Node ≥ 22.12. TypeScript stays on 6.x because
  svelte-check 4.7.8 supports TypeScript 5–6 only; vite 8.3.8 was published on the day of pinning, so 8.3.7 was taken.
  Spec: §14, R-L2.
- **One npm project at the repository root** (`package.json`, lock file); Vite root is `ui/`, output `ui/dist`. Scripts:
  `build` (vite build → `ui/dist`), `test` (Vitest), `check` (svelte-check with `--fail-on-warnings`),
  `test:contrast`, `ui:harness`, `ui:screenshots`; the web-build slice added `web`, `preview`, `test:e2e`,
  `check:web` and `check:dist` ("Web build"). Spec: §15.1, §15.2.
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
  `window.__JUCE__.backend.emitEvent("vtx3", json)` / listener on `"vtx3"`) and `PortTransport` (web:
  `port.postMessage(json)` both ways), and the `Bridge`, which implements every UI action as one §12 message and writes
  the store only from decoded messages. `ui/src/protocol.ts` is the only module that knows message shapes; it accepts
  JSON strings or parsed objects and `{"t":"batch","m":[...]}`, and drops malformed messages. Messages other than
  `snapshot` (and the page's `midi_inputs`) are ignored until the first snapshot. Spec: R-S3, §9.4.
- Web MIDI (`midi_inputs` in, `midi_enable` out) travels over the same transport; the page answers it, so the port the
  page hands to the UI must reach both the page and the worklet (e.g. a MessageChannel the page forwards).
- **Web page seam (not in §12):** `ui/src/main.ts` mounts the desktop UI when `window.__JUCE__` exists; otherwise it runs
  the §5.6 environment checks and then imports the page's engine module `vtx3-web.js` (served next to `index.html`,
  i.e. built into `ui/public/` by the web slice), whose `loadEngine()` resolves to `{ port, services: { start() } }`
  (`start` runs on the dismissing gesture: resume audio, request Web MIDI). A missing module or a rejected
  `loadEngine()` shows the WebAssembly problem screen; a rejection with `WebProblem` shows its own text.
- Bulk releases (blur, play off, text focus, page hide) send one `release_keys` when computer-keyboard keys are held;
  single key-ups send `key … on:false` with the note stored at key-down.
- A file the browser cannot read is reported with `{"t":"file_read_error","name":…}`; the core raises "Could not read
  ‹file name›" (added to §12 by the Panel slice), so the UI formats no notice. Spec: §5.4.
- `set` values are always sent as JSON integers (the bridge rounds defensively; every control already computes
  integers). `param.source` (now including `test`) is not used by the UI: every change is applied the same way.
- Snapshot tokens stay inside the core bridge: it answers a UI `hello` with exactly one `snapshot`, built from its
  mirror at the matching `SnapshotEnd`, in order with the incremental messages, and the `snapshot` JSON carries no
  token. The UI therefore applies every `snapshot` it receives as the complete state; a snapshot can never be older
  than a message that follows it. `slot_name` arriving only for changed names needs no UI handling.
- Speed button: the core's tooltip legend is the printed `SLOW/FAST` (`SLOW/FAST: SLOW` / `SLOW/FAST: FAST`), matching
  the panel legend and ARIA name.
- Type-in fields pre-fill with the core's `typed` text; Service fields show `display` (`0.70 Hz`) and switch to `typed`
  (`0.70`) while focused.

### Web start card and problem screens (§5.6)
- The card covers the window; it is dismissed by a click (the full pointer-down/up/click sequence is swallowed) or by a
  key-down, whose key-up is swallowed too. Esc does not dismiss it: browsers do not count Esc as a user activation, so
  audio could not start from it. LEDs stay dark until the gesture.
- Problem texts (UI replaced): not cross-origin isolated → "VTX-3 needs to be opened from http://localhost:5173
  (cross-origin isolation is off). Start it with npm run web."; no AudioWorklet → "VTX-3 needs a browser with AudioWorklet
  support. Open it in current Chrome or Edge, or in Safari 17 or later."; engine/WASM load failure → "VTX-3 could not load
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

### Build
- `plugin/CMakeLists.txt` carries the §9.3 `juce_add_plugin` block verbatim. JUCE itself drops AU on non-Apple
  platforms, so the block needs no per-OS edits. macOS universal binaries come from
  `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` (CI); local builds may use the host architecture. JUCE's
  recommended config and warning flags are used, but not its LTO flags: LTO could inline core code across the
  R-E14 flag boundary. Spec: §9.2, §9.3.
- **The UI bundle from a clean checkout:** the build runs `npm ci` whenever `package.json` or
  `package-lock.json` changes (stamp `node_modules/.package-lock.json`) and `npm run build` whenever a file under
  `ui/` changes. This needs Node ≥ 22.12 and npm at build time. `-DVTX3_UI_DIST_DIR=<dir>` uses an already built
  bundle instead, with no npm (e.g. a CI job that builds the UI once). `plugin/cmake/pack_ui.cmake` packs the
  bundle into one zip (`file(ARCHIVE_CREATE)`, sorted paths, MTIME 0, and it fails on raster files, AC-SC3).
  `juce_add_binary_data` embeds that zip: the bundle's file names carry content hashes, so they are not known when
  CMake configures, but the zip's name is fixed. At run time the zip is unpacked once (`juce::ZipFile`) and
  served by the `WebBrowserComponent` resource provider, with the MIME type taken from the extension. There is no
  HTTP server and no file path. Spec: §9.4, R-L2.
- **WebView2 SDK (Windows):** NuGet `Microsoft.Web.WebView2` **1.0.3485.44** (the version JUCE 9.0.5's
  `FindWebView2` names), SHA-256 `bc09150b179246ac90189649b13be8e6b11b3ac200e817e18df106e1f3cf489e`. CMake
  downloads it into `<build>/_deps/webview2/` at configure time and hands it to JUCE through
  `JUCE_WEBVIEW2_PACKAGE_LOCATION`. The loader is static (`JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`).
  WebView2 keeps its user data in `%TEMP%\VTX-3-WebView2`, because the host's folder may not be writable. Its
  background is `--body`. Spec: R-L2, §9.2.
- **pluginval:** **v1.0.4**, the latest stable release; the v2.0.0 betas are not used. `tools/run_pluginval.sh`
  downloads the release zip into `.cache/pluginval/` (git-ignored) and checks its SHA-256 (macOS `3c4c533b…`,
  Linux `c01c49d8…`, Windows `c08e61ce…`, pinned in full by AudioPluginsCore). It then runs
  `--strictness-level 5 --validate-in-process`. Spec: AC-PL1, R-L2 (pluginval is GPL-3: never committed or
  linked).
  - VST3 is validated from the build's artefacts.
  - AU is validated from `~/Library/Audio/Plug-Ins/Components`, where hosts and `auval` find it
    (`COPY_PLUGIN_AFTER_BUILD`).
- **`vtx3_plugin_tests`** is a `juce_add_console_app` target that compiles the plugin sources, without a format
  wrapper, together with Catch2 (custom `main` with `ScopedJuceInitialiser_GUI`). It is discovered by
  ctest with the prefix `plugin: `.
  - Time is simulated: tests render blocks and call the 60 Hz timer body (`Processor::pump`) themselves, so
    "within 2 s" means 2 s of rendered samples.
  - On Linux the tests that create an editor are compiled out: WebKitGTK runs in a child process that a test
    executable's own `main` cannot host.
  - Spec: §13, AC-S3.1.

### Host parameters, programs, state (§4.6, R-S1–R-S3)
- The 32 parameters come from the core's parameter table:
  - IDs are the bridge keys, with `juce::ParameterID` version hint 1; names are the legends; ranges and defaults
    are the INIT values.
  - Types are as §4.6: Bool for `perc_4`, `perc_223`, `rot_on`; Choice for `u_sel`, `l_sel`, `rot_fast`, with
    the §4.6 choice names; Int for the rest.
  - Every value string is `text::hostValue`: R-P3 for Int, `OFF`/`ON`, and the choice names. Drawbar strings
    follow the current drawbar-law trim.
  - **Host text entry:** first `text::parseTyped` (the panel's typed entry). If that fails, an exact value
    string is accepted, because a host may write back a string it displayed. Bool and Choice parameters also
    accept their strings case-insensitively, or the stored integer. Anything else keeps the current value (the
    revert rule of R-U1).
  - Spec: §4.6, R-P3, R-U1.
- **Host writes:**
  - A write may arrive on any thread. It is parked in one atomic slot per parameter (latest wins).
  - `processBlock` forwards it with `postFromAudio(SetParam, Host)`. While no `processBlock` has run for
    200 ms, the message-thread timer forwards it with `post()` instead (a host that sets parameters while
    stopped).
  - A write equal to the value both sides last agreed on is dropped. This is the "unchanged value has no effect"
    rule of §4.6, and it also absorbs hosts that echo a reported value back.
  - Spec: §4.6, R-E1.
- **Core-originated changes** (panel, CC, program change, slot selection, file, state) are reported with
  `setValueNotifyingHost` on the message thread, only when the parameter's value differs. That gives one
  notification per changed parameter, and a snapshot or reload that changes nothing reports nothing.
  - A thread-local guard stops the processor's own parameter listener from seeing the report, so nothing is
    applied back to the core.
  - `ParamChanged` events with source Host are never reported.
  - Panel `GestureBegin`/`GestureEnd` events become `begin`/`endChangeGesture`, kept balanced per parameter.
  - Spec: R-S3.
- **`setStateInformation`** decodes the blob on the calling thread as well, so that host parameters and program
  names follow at once: a host may read them right after loading. It uses `setValueNotifyingHost` on the message
  thread and the raw `setValue` elsewhere. The core's events for the same load then change nothing.
  - A blob longer than `StateBlob::kCapacity` is truncated, fails its CRC and resets (§4.7 unreadable).
  - `getStateInformation` calls `idle()` first, so commands queued while audio is stopped are included.
  - Spec: §4.7, R-D1, AC-PL3.
- **Host programs:**
  - `setCurrentProgram` (any thread) parks the index (latest wins) and `getCurrentProgram` returns it at once.
    The selection enters as `SelectSlot` with source Host, so the core does nothing when it is the current slot.
  - Program names and the current program follow `SlotName`/`CurrentSlot` events.
    `updateHostDisplay(programChanged)` is sent at most once per timer tick.
  - `changeProgramName` from the host is ignored: §4.3 allows no other way to rename.
  - Spec: §4.6, F-3, §4.3.
- **Audio:**
  - Buses: no input, stereo output or mono (the left channel); extra channels are cleared.
  - Output samples below `FLT_MIN` are flushed to 0, because hosts and pluginval reject subnormal output.
    `ScopedNoDenormals` is not used, because FTZ/DAZ flags would change the core's arithmetic (R-E14).
  - The tail is 0 s (keying is instantaneous).
  - `setLatencySamples(latencySamples())` is called in the constructor and in `prepareToPlay`.
  - Spec: §9.3, R-E1, R-E14.
- **Build kind:** standalone or plugin follows the processor's `wrapperType`. `ConfigurePlatform` is posted in
  the constructor and applied by `idle()` before anything else, so the plugin starts with keyboard play off.
  Spec: §4.4, AC-K2.2.

### Editor (§4.4, §5.1, §5.4, §5.6, R-K2, R-S3)
- **Bridge connection:** the bridge marks the UI connected on `hello` and answers with the snapshot, which
  carries the build kind and any pending notice.
  - Every timer tick polls all events, then calls `Bridge::flush()` once (at most 60 Hz, batched).
  - Closing the editor posts `ReleaseKeyboardKeys` and calls `uiDisconnected()`; the engine keeps running.
  - A hidden web view is blanked and reloaded by JUCE (its default), and the reloaded page connects again with
    `hello`.
  - Spec: R-S3, §5.3, F-7, R-K2.
- **Zoom:**
  - The window opens at the saved window scale, or at the zoom percentage when no window scale has been saved.
    Otherwise Fit applies the first-open rule against the primary display's user area, less 48 px for the title
    bar or the host's frame. The chosen scale is then saved (`WindowScale`).
  - A percentage selected in Settings resizes the editor at once and saves the scale.
  - A resize by hand sets `WindowScale` from the width and selects Fit. A resize counts as "by hand" when it
    does not come from the editor's own `setSize`, happens while the editor is showing, and stays within
    700 × 240 … 2800 × 960. Teardown and hide resizes are therefore ignored; without this, quitting saved 50 %.
  - The editor has no corner resizer, because the native web view would cover it. The host's frame, or the
    standalone window, resizes the editor through a fixed-aspect constrainer.
  - Spec: §4.4, §5.1.
- **§5.6 fallback:** the web view counts as missing when the WebView2 runtime fails to start
  (`areOptionsSupported` with the WebView2 backend), and on Linux when `libgtk-3.so.0` or
  `libwebkit2gtk-4.1.so.0`/`-4.0.so.37` cannot be loaded. The editor then shows the §5.6 sentence verbatim in a
  JUCE `Label`. Spec: §5.6.
- **File dialogs** are native `FileChooser`s, launched asynchronously and starting in the user's Documents
  folder (§14).
  - Open: `*.vtx3;*.vtx3bank`. The message thread reads at most 1 MiB + 1 byte, so that the core itself rejects
    a larger file, and hands the bytes to `Bridge::importFile`. A file that cannot be read goes to
    `Bridge::fileReadError`.
  - Save: proposes the core's export name and writes with `File::replaceWithData`. A failure raises "Could not
    write ‹full path›". Cancel changes nothing.
  - Spec: §5.4, F-5.

### Standalone (§9.4, F-1, F-7, R-D2, §5.5)
- **Own device holder:** the app has its own small holder (`AudioDeviceManager`, `AudioProcessorPlayer` and a
  `PropertiesFile`) instead of `StandalonePluginHolder`. That holder reloads JUCE's own saved plugin state
  (`filterState`), and its MIDI auto-open re-enables every device at each start.
  - The properties file is JUCE's standard standalone one (`VTX-3.settings` under
    `~/Library/Application Support`, `%APPDATA%`, or `~/.config` on Linux). It holds the device setup
    (`audioSetup`) and the identifiers of every MIDI input seen so far (`knownMidiInputs`).
  - A MIDI input seen for the first time is enabled; the user's choices for known inputs are kept.
  - Any key `filterState` is removed, so JUCE's state saving is off.
  - Spec: §4.4, §9.4.
- **MIDI devices:** when an enabled MIDI input disappears, or is switched off in the selector,
  `ReleaseMidiKeys` is posted: switching an input off must not leave notes hanging. The list is watched with
  `MidiDeviceListConnection`. Spec: R-M1.
- **Settings "Audio/MIDI devices…"** opens JUCE's `AudioDeviceSelectorComponent` (output, rate, buffer, MIDI
  inputs) in a non-modal dialog window titled "Audio/MIDI devices"; a second request brings it to the front.
  - The status message "No audio output available." shows while there is no current device or it has no active
    output channel. Everything else keeps working.
  - Spec: §5.5, §5.3, §10.
- **Window:** a `DocumentWindow` with a native title bar, minimise and close buttons, and the editor as its only
  content. The editor's fixed-aspect limits apply to the content area inside the native frame
  (`BorderedComponentBoundsConstrainer`). Close quits the app. Spec: §9.4, §5.1.
- **F-1:** the processor is created and `state.bin` is loaded before the audio device starts, so MIDI works from
  the first render.
  - At most 64 KiB + 1 byte is read.
  - A missing file means first run.
  - A path that is not a regular file, or a read error, renames it to `state.bad` (replacing an older one) and
    raises "State was reset.".
  - Bytes that fail §4.7 are reset by the core with the notice, and the file is renamed to `state.bad`.
  - A zero-length `state.bin` is the §4.7 zero-length blob: first-run state, no notice, not renamed.
  - The notice reaches the UI through the bridge's "raised while no UI is connected" slot.
  - Spec: F-1, §4.7, §5.3.
- **F-7 save:**
  - Timing: 1 s after the last `StateChanged`, or 5 s after the first unsaved one while changes continue. A
    failed save counts as a new change, so retries follow the same 1 s / 5 s schedule.
  - Write: a per-process temporary file `state.bin.tmp-<pid>` (two processes may save at once, §3), then a
    rename over `state.bin`. A failure removes the temporary file and leaves `state.bin` untouched.
  - Reason: the operating system's error text (`std::error_code` / `errno`).
  - On failure the notice shows once when saving starts failing; the status message and the Settings line show
    while it keeps failing and clear on the next success.
  - Quit: the editor closes (keyboard notes released) and the audio device stops. Then `prepare()` plus
    `idle()` apply every command still queued (a STORE in the last moment), and the state is saved.
  - Spec: F-7, AC-F7.1.
- **Test builds:** the CMake option `VTX3_STANDALONE_TEST_BUILD` (default: `VTX3_BUILD_TESTS`) enables two
  environment variables; release builds (tests off) ignore both.
  - `VTX3_STATE_DIR` (R-D2) holds `state.bin`, `state.bad` and `VTX-3.settings`, so tests never touch the user's
    files.
  - `VTX3_LAUNCH_CHECK_MS=N` makes the app print the window, web-view, UI-connection and audio-device status to
    stdout after N ms, quit through `JUCEApplication::quit()`, and print whether `state.bin` was written. The
    launch check thus needs no OS permission: no UI scripting, no Apple Events, no screen capture.
  - Spec: R-D2, KICKOFF "How to work" 5.3.

## Web build

### Toolchain and build
- **Pins:** emsdk / emcc 6.0.13 (locally `source ~/emsdk/emsdk_env.sh`; `web/build.sh` refuses any other emcc version),
  Playwright 1.65.0 with its Chromium revision 1254 (158.0.8127.18) and WebKit revision 2388
  (`npx playwright install chromium webkit`), axe-core 4.14.0 (MPL-2.0, test only, released 2026-10-05). Node ≥ 22.12
  as for the UI. Spec: §14, R-L2.
- **`web/build.sh`** (macOS, Linux): `emcmake cmake -DVTX3_BUILD_WEB=ON -DVTX3_BUILD_TESTS=OFF` in `build-wasm-web/`
  (Ninja when present), `cmake --build --target vtx3_web -j 8` (`JOBS`, `EMSDK`, `BUILD_DIR` override), then copies the
  page module. Outputs, all in `ui/public/` (gitignored): `vtx3-core.js` + `vtx3-core.wasm` (emscripten,
  `web/worklet.cpp` + the release `vtx3_core`) and `vtx3-web.js`, `vtx3-web-engine.js`, `vtx3-web-store.js`,
  `vtx3-web-midi.js` (`web/page/`, plain ES modules with JSDoc types checked by `npm run check:web`; no bundling step).
  Spec: §15.2.
- **Flags:** compile `-O3 -msimd128 -sWASM_WORKERS` plus the R-E14 determinism flags for the core and the glue (shared
  memory needs atomics and bulk memory in every object file, so `web/CMakeLists.txt` adds `-msimd128 -sWASM_WORKERS`
  to `vtx3_core` in the web build tree only); link `-sAUDIO_WORKLET -sWASM_WORKERS -sENVIRONMENT=web -sMODULARIZE
  -sEXPORT_ES6 -sEXPORT_NAME=createVtx3Core -sINITIAL_MEMORY=64MB -sALLOW_MEMORY_GROWTH=0 -sSTACK_SIZE=1MB`. Fixed
  memory because the audio thread holds views into it. No `-mrelaxed-simd`, no resampler. Spec: §15.2, R-E14, R-E1.

### Threads, bridge, transport
- **The core lives on the page's main thread.** Emscripten Wasm Audio Worklets instantiate the module on the main
  thread and share its memory with the audio worklet thread, which matches the core's threading model (§9.4): the main
  thread holds the producer, consumer and host roles (constructs the `Instrument` at the context's rate with maxBlock
  128, posts `ConfigurePlatform` 1, `loadState`, `saveState`, runs `vtx3::Bridge` with `Platform::Web`, calls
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
  whenever the browser's autoplay policy lets it run before the gesture — WebKit starts it by itself a moment after
  construction); the audio worklet thread and the "vtx3" node are created while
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
  (`ReleaseMidiKeys`, R-M1). While audio runs the release travels as a marker in the MIDI ring and the audio thread
  enters it with `Instrument::postFromAudio()` at the first block start after every piece queued before it, so a
  note-on that arrived just before the unplug cannot overtake the release and stick (a release through the command
  queue could, because MIDI is scheduled one quantum ahead); without audio it goes through `post()`. **Gap:** unchecking an input also releases the MIDI-held keys, because its note-offs no
  longer arrive (the simplest reading: unchecking = the input disappears for VTX-3). Spec: §4.4, §5.5, R-M1.

### Persistence (R-D3, F-7)
- IndexedDB `vtx3` version 1, object store `state` (out-of-line keys), `current` = the §4.7 blob as a `Uint8Array`
  (copied out of the shared memory), `devices` = array of strings. Opening times out after 5 s (= no IndexedDB).
  A stored `current` that is not binary is handed to the core as a one-byte blob (corrupt → first-run state and the
  notice "State was reset."); one longer than `StateBlob::kCapacity` is cut and fails its CRC the same way.
- **Schedule:** a `StateChanged` event marks a change; the save runs 1 s after the last change, at the latest 5 s
  after the first unsaved one; `visibilitychange` (hidden) and `pagehide` first pump the event queue, then save at once
  if anything is unsaved. Writes call `IDBTransaction.commit()` so a save started in `pagehide` is sent before the page
  goes. **Gap:** `beforeunload` triggers the same final save, because WebKit drops an IndexedDB write begun in
  `pagehide` when the page reloads or closes (measured: the edit was lost on reload and on close) but completes one
  begun in `beforeunload`; the handler never sets `returnValue`, so no prompt appears. Nothing is written before the
  first change. Measured under Playwright: a reload within 1 s of an edit keeps it in Chromium and WebKit (10/10
  each); closing the tab keeps it in WebKit, but Chromium aborts the IndexedDB write begun while the tab closes (7 of
  10 runs lost it) and nothing in IndexedDB outlives the page. F-7 accepts that ("An action interrupted by a close or
  reload is lost, with any edits after the last save"), and AC-F7.1's web case is the reload, so the e2e suite tests
  the reload and the hidden-page save, not a tab close. Spec: F-7, AC-F7.1.
- **Failures:** without IndexedDB the status "Changes will not be saved in this browser." shows from the first
  snapshot on and nothing is retried. A failing write raises the notice "Could not save state: ‹browser error text›"
  once when saving starts failing (§5.3 lists this notice with "the operating system's or browser's error text") and
  the same status while it keeps failing; the save is retried with the next change or the final save, and a write that
  succeeds clears the status. Spec: F-7, §5.3, §8.

### Serving, test build, checks
- `npm run web` = `node web/serve.mjs`: Vite's JS API with `ui/vite.config.ts`, port 5173 strict, COOP `same-origin` +
  COEP `require-corp` on every response (also public files and `vite preview`). A taken port exits with "VTX-3: port
  5173 is already in use. …"; a missing WASM build in `ui/public/` exits with a message naming `web/build.sh`.
  `npm run preview` = `--preview`: serves `ui/dist` and requires it to contain the WASM build (`npm run build` after
  `web/build.sh`). Spec: §15.2.
- **Test build** (SPEC §10): `npm run web -- --test` (Vite mode `test`) serves `web/test/vtx3-web.js` in place of the
  page module (and `/vtx3-test-*.js` from `web/test/`): a `navigator.requestMIDIAccess` double (grant / reject / absent,
  inject, plug, unplug) and an AnalyserNode tap (in the test page only, `AudioNode.prototype.connect` also feeds the
  worklet node's output into an AnalyserNode), then the unchanged production engine. Tests configure it with
  `window.__vtx3TestConfig` from `page.addInitScript`. Nothing from `web/test/` reaches `ui/public` or `ui/dist`;
  `web/check-dist.mjs` (`npm run check:dist`, also AC-SC3) fails on `vtx3-test-*` files or the `__vtx3Test` marker
  there, and on png/jpg/jpeg/gif/webp/bmp files or non-SVG `data:image/` URIs. Spec: §10, AC-SC3.
- **e2e** (`npm run test:e2e` = `npm run build` + `playwright test -c tests/e2e/playwright.config.ts`): Chromium and
  WebKit projects, viewport 1400 × 560 (the canvas at exactly 100 %, so pointer distances are logical px), 4 workers
  (`VTX3_E2E_WORKERS`), web server `npm run web -- --test` (`VTX3_E2E_PREVIEW=1`: the production bundle via
  `npm run preview -- --test`), results in `test-results/`. Expected tooltip strings, canonical files and the Tab order
  are written in `tests/e2e/helpers.ts` from SPEC.md, not from UI or core code. "Silence" is < −100 dBFS: the R-E14
  anti-denormal offset leaves ≈ −306 dBFS. Web MIDI tests also run in WebKit through the double (Safari itself has no
  Web MIDI, §9.2). Spec: §13, §10.
- **AC-SC1 baselines:** Chromium only, stored per project and OS in `tests/e2e/__screenshots__/<project>-<os>/`
  (`toHaveScreenshot`, at most 0.1 % differing pixels, animations off, caret hidden); viewports 700 × 240, 1400 × 480
  and 2800 × 960 give 50 / 100 / 200 % with Fit. §13.4 names Chromium on Linux: the Linux set
  (`chromium-linux/`) is generated in Playwright's Ubuntu image by `tests/e2e/linux-docker.sh --update-sc1` (below)
  and committed; the macOS set (`chromium-darwin/`) is kept for local runs on a Mac. The path template
  `{projectName}-{platform}` keeps both apart. Spec: AC-SC1.

### Linux run in Docker (macOS)
- **`tests/e2e/linux-docker.sh`** runs the e2e suite on Linux from a Mac (the only way to check the §13 "on Linux"
  UI criteria there): image `mcr.microsoft.com/playwright:v1.65.0-noble` (Playwright 1.65.0 = the pinned
  `@playwright/test`, Ubuntu 24.04, Chromium 1254 and WebKit 2388), pinned by its multi-platform index digest
  `sha256:6e3fb709361521eb27161606e6da6d2674e5e89fa16516cb37d6fdd91372273d` and run as `linux/amd64` (manifest
  `sha256:bc4fbb329a25287ed23e9216c97063646abdd1bf2da669a9895fa3e2078b2302`), because CI runners are x86_64; Docker
  Desktop emulates it on Apple silicon. The WASM comes from `web/build.sh` on the host (its output is
  platform-independent); the working tree is copied into a fresh container (`docker create` / `docker cp`, no bind
  mount) without `node_modules`, `npm ci` runs inside, and the same commands as CI's `web` job follow (dev server,
  production bundle, `check:dist`). Container user root, `--ipc=host` and `--init` as Playwright recommends.
  Spec: §13, AC-SC1, KICKOFF "Operating systems you are not running on".
- **WebKit on Linux runs a new AudioContext by itself** about 120 ms after construction (measured in the image),
  while the page is still opening IndexedDB; the page attached its `statechange` listener only after that, so the
  context kept running before the start gesture (AC-SC2 failed there). The page now watches the context from
  construction on and suspends it whenever it runs before the gesture; an e2e test forces that order in both
  browsers (a self-starting context, IndexedDB answering 500 ms late). Spec: §5.6, F-1, AC-SC2.
- **Browsers adjust download names.** The web export proposes the §4.5 export name as the `download` attribute;
  WebKit on Linux replaces every space in it with `_` (`VTX-3 bank.vtx3bank` arrives as `VTX-3_bank.vtx3bank`),
  and Chromium replaces a leading space with `_`. That is the browser's file naming, outside VTX-3, so AC-F5.1
  checks the proposed name exactly and the browser's suggestion against it (spaces → `_` on WebKit/Linux only).
  Spec: §4.5, §5.4, AC-F5.1.
- The F-7 test "at least every 5 s while changes continue" now changes the value in one direction only: with
  alternating Up/Down the 5 s save could store exactly the earlier blob (an even number of steps) and the test missed
  it whenever its loop period put the save there, as it did on every Linux run. Spec: F-7.

## CI, licences, benchmarks

### Workflows (§15.1, owner CI rule)
- **Triggers.** `.github/workflows/ci.yml` (full suite) runs on `pull_request: branches: [main], types: [opened,
  reopened, synchronize]` and `workflow_dispatch` only. `.github/workflows/smoke.yml` runs on `push: branches:
  [main]`. Nothing runs for pushes to other branches or for pull requests into `develop/**` / `epic/**`: per-slice
  verification is local (README). Both use `concurrency` with `cancel-in-progress: true` (CI grouped per pull
  request, smoke per ref), `permissions: contents: read` and a `timeout-minutes` per job. Spec: §15.1.
- **Jobs of ci.yml:**
  - `licences`: the R-L2–R-L5 scripts and AC-L1.1 / AC-L4.1 / AC-L5.1.
  - `ui`: `npm run check`, `npm test`, `npm run test:contrast`, `npm run build`, `npm run check:dist`.
  - `desktop` (matrix): the AC-B1 README commands from a clean checkout (configure with `VTX3_BUILD_PLUGIN=ON VTX3_BUILD_TESTS=ON`, build, `ctest`), pluginval (AC-PL1), the signing
    steps. `ctest` covers the core suite (with the AC-E1.3 golden hashes, so each OS must reproduce the committed
    renders), the plugin tests and the AC-L tests.
  - `wasm`: `tests/run_wasm_tests.sh` under Node 22.
  - `web`: `web/build.sh`, `npm run check:web`, `npm run test:e2e`, the same suite with `VTX3_E2E_PREVIEW=1`
    against the production bundle, `npm run check:dist`.
  - `bench`: AC-N1.1.
  - AC-SC3 is the Web slice's `web/check-dist.mjs`; no second script exists. Spec: §13, §15.1.
- **Runners:**
  - `macos-15`, universal (`-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64`) with `-DCMAKE_OSX_DEPLOYMENT_TARGET=13.0`,
    because §9.2 names macOS 13+ and no CMake file sets a deployment target. The full core suite also runs on
    the x86_64 slice under Rosetta (cross-architecture determinism, R-E14).
  - `windows-2022`: VS 2022 MSVC x64 with Ninja through `ilammy/msvc-dev-cmd`. Git's `/usr/bin/link` is
    removed first, so that it cannot shadow MSVC's linker in Git Bash.
  - `ubuntu-24.04`, the §9.1 runner. ctest and pluginval run under `xvfb-run -a`.
  - Spec: §9.2, §15.1, AC-PL1.
- **Ubuntu packages** are those that JUCE 9.0.5's `docs/Linux Dependencies.md` names for the linked modules:
  `libasound2-dev`, `libfreetype-dev`, `libfontconfig1-dev`, the X11 `-dev` packages, `libwebkit2gtk-4.1-dev` and
  `libgtk-3-dev`, plus `build-essential pkg-config cmake ninja-build xvfb xauth`. Some are left out on purpose:
  curl (`JUCE_USE_CURL=0`), JACK (`JUCE_JACK` 0), LADSPA (no hosting) and OpenGL (`juce_opengl` not linked).
  Spec: §9.2, §15.1.
- **Pins:**
  - Actions, by commit SHA: `actions/checkout` v7.0.1 `3d3c42e5aac5ba805825da76410c181273ba90b1`,
    `actions/setup-node` v7.1.0 `949feb2413d6458794dcd2491c4babbbce0c15c1`, `actions/setup-python` v7.1.0
    `6d4fd22b20465ccc0f7354476588e8df7c9ca0e0`, `actions/cache` v6.1.0 `55cc8345863c7cc4c66a329aec7e433d2d1c52a9`,
    `actions/upload-artifact` v7.0.2 `cf430e030ddbb5b0abf93d22962f4752f3646cd9`, `ilammy/msvc-dev-cmd` v1.13.0
    `0b201ec74fa43914dc39ae48a89fd1d8cb592756`.
  - Node 22.23.4, the latest 22.x on 2026-11-11. Python 3.12. emsdk cloned at its tag `6.0.13` (commit
    `35659964bc2762fffec0d257997fb61475f765b7`) by the local action `.github/actions/emsdk`.
  - The WASM tests and the benchmark run with Node 22: `NODE` is set to setup-node's binary, because
    `emsdk_env.sh` would otherwise put emsdk's bundled Node first.
  - Spec: §13 (Node 22), §14.
- **Caches:**
  - npm `~/.npm` (setup-node, keyed by `package-lock.json`).
  - `~/emsdk` per version, including the system libraries emcc builds on first use.
  - Playwright browsers `~/.cache/ms-playwright`, keyed by the lock file.
  - ccache for the macOS and Linux desktop legs, where JUCE dominates the build time, keyed per OS and commit
    and restored by prefix. It is enabled through the `CMAKE_<LANG>_COMPILER_LAUNCHER` environment variables, so
    the configure command stays the README's.
  - Not cached: the JUCE checkout (a shallow fetch of a few seconds) and the Windows compile (ccache with MSVC
    depends on the debug-information flags).
  - Spec: §15.1.
- **Signing.** The macOS steps import a certificate into a temporary keychain and `codesign` (hardened runtime,
  JUCE's entitlements) the VST3, AU and app. With the notarisation secrets they also `notarytool submit --wait`
  and staple. The Windows step uses `signtool` with SHA-256 and an RFC 3161 timestamp on `VTX-3.exe` and the VST3.
  - Secrets: `MACOS_CERTIFICATE` (base64 .p12), `MACOS_CERTIFICATE_PASSWORD`, `MACOS_SIGNING_IDENTITY`,
    `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`, `WINDOWS_CERTIFICATE` (base64 .pfx),
    `WINDOWS_CERTIFICATE_PASSWORD`.
  - Job-level env flags derived from the secrets decide whether each step runs, so without the secrets the steps
    are skipped (also on pull requests from forks). Signed builds are uploaded as artefacts for 14 days.
  - Spec: §15.1.
- **AU in CI:** `AudioComponentRegistrar` is restarted before pluginval, so that the freshly installed component
  is registered. Spec: AC-PL1.
- **AC-SC1 in CI** compares against the committed Chromium-on-Linux baselines and never runs
  `--update-snapshots`; a missing baseline fails. Spec: AC-SC1.
- **Smoke (phase 2):** on ubuntu-24.04 it builds `vtx3_tests`, then runs `"AC-E1.3*,AC-E4.1*" --warn
  UnmatchedTestSpec` (one golden render set and the harp table), `tools/check_licences.py titles` and
  `tools/check_branding.py`. The alternatives are comma-separated because Catch2 v3 joins separate test-spec
  arguments with AND. `--warn UnmatchedTestSpec` fails the run if either name stops matching. Spec: owner rule.
- **Test names on Windows:** `vtx3_tests` carries a manifest (`tests/common/utf8.manifest`) that makes UTF-8 its code
  page. ctest passes each test name on the command line, and Windows otherwise converts the section sign in some
  names to the ANSI code page, so that Catch2 finds no such test and fails. Spec: AC-B1.
- **Benchmark command:** `tools/bench/run_bench.sh` (S8), whose output is also copied into the job summary.
  Spec: AC-N1.1.

### Licence check (R-L3, AC-L1.1)
- **What counts as a title:**
  - The three title words (general, public, then licence or license) in any case, separated by any run of
    whitespace or comment characters (`/ * # ; ! ' " < > ( ) [ ] { } = + | -`). A title wrapped across comment
    lines therefore still matches.
  - With "GNU" in front or without it. With "Affero" / "GNU Affero" in front it is reported as the AGPL.
  - Not matched when the word before is "Lesser" or "Library": those are the LGPL's titles, which R-L3 does not
    name, and §15.4 lists LGPL system libraries.
  - Abbreviations and SPDX identifiers (GPL-3.0, AGPL-3.0-only) are not titles. DECISIONS.md and LICENSES.md
    name pluginval's licence this way.
  - The script and its test build the words from fragments.
  - Spec: R-L3.
- **Scope:**
  - Every git index entry except gitlinks (submodules), `docs/`, `SPEC.md` and `KICKOFF.md`, read from the
    working tree. Untracked files are not checked.
  - Binary files are scanned too, decoded as UTF-8 with replacement.
  - Spec: R-L3.
- **Test (AC-L1.1)**, `tests/compliance/test_compliance.py`:
  - It copies every tracked file into a temporary directory, runs `git init` and `git add`, and checks that the
    copy passes.
  - It then plants the title in `core/organ/constants.h` and expects a failure naming the file.
  - It also covers the variants (AGPL, without GNU, upper case, British spelling, wrapped), the non-matches
    (LGPL titles, SPDX ids), the three exclusions, and untracked versus tracked files.
  - Spec: AC-L1.1.
- **Registration:** the three AC-L classes are ctest tests named with their AC IDs. They are registered in
  `tests/CMakeLists.txt`, native builds only, with `find_package(Python3 3.10 REQUIRED)`, so a test-enabled native
  configure needs Python. They can also be run directly with `python3 tests/compliance/test_compliance.py -v`,
  and CI runs them in the `licences` job and inside each desktop ctest. Spec: §13.

### LICENSES.md and the licence rule (R-L1, R-L2, R-L4, AC-L4.1)
- **Machine-readable shipped list** (`tools/check_licences.py components`):
  - The JUCE modules the plugin links: the `juce::` targets of `plugin/CMakeLists.txt` plus
    `juce_audio_plugin_client`, closed over the `DEPENDS_ON` relations of JUCE's `JUCE.spdx.json`.
    That gives 13 modules.
  - The third-party packages those modules `CONTAIN` in the SPDX file, minus those this configuration does not
    compile. ASIO SDK (`JUCE_ASIO` 0), AAX SDK (not in `FORMATS`), Oboe (Android) and LV2/lilv/serd/sord/sratom
    (no LV2) stay out only while `plugin/CMakeLists.txt` keeps them off.
  - The WebView2 SDK pin.
  - The Emscripten runtime that emcc links into the web build (the pin of `web/build.sh`).
  - `npm ls --omit=dev --all --json --long`, or the lock file's non-dev entries when `node_modules` is absent.
  - The `@font-face` families of `ui/src/fonts/fonts.css`.
  - Spec: R-L4, AC-L4.1.
- **Matching rule:** each shipped item needs a table row in a `## … Shipped components` section whose first cell
  is its name and which contains its version and licence. JUCE's own code, including the
  `@juce-framework/webview` interop script compiled into `juce_gui_extra`, must say "Starter": VTX-3 uses JUCE
  under the JUCE 9 Starter EULA, never under its AGPL option. A missing `docs/LICENSES.md` fails the check.
  Spec: R-L1, R-L4.
- **R-L2 licence rule:** it is applied to every package of `package-lock.json`, so every platform's optional
  packages count.
  - Production packages: MIT, MIT-0, BSD-2/3-Clause, 0BSD, ISC, Zlib, Apache-2.0, BSL-1.0 or OFL-1.1 (0BSD and
    MIT-0 are read as BSD and MIT).
  - Build and test packages: the same, plus MPL-2.0. Today that adds `lightningcss` 1.33.0 (Vite's CSS tool) and
    `axe-core` 4.14.0.
  - Every build/test package is listed by name, version and licence in the "Build and test tools" section
    (`tools/check_licences.py npm-table` prints the rows), which makes R-L2's "each recorded in
    docs/LICENSES.md".
  - Nothing shipped may have a GPL-family licence (R-L1).
  - Spec: R-L1, R-L2.
- **Not under the allowed-licence rule:**
  - JUCE's vendored libraries (libpng-2.0, IJG, MIT-Modern-Variant, public-domain pslextensions, BSD, Zlib,
    Apache-2.0, MIT). R-L2's JUCE row covers them, and they are listed in LICENSES.md §1.1.
  - Tools that are only executed, never linked and not in the repository: Git (GPL-2.0), GCC (GPL-3.0 with the
    runtime library exception), the npm CLI (Artistic-2.0) bundled with Node, and Python (PSF-2.0). Like
    pluginval, they are not components of VTX-3, and they are listed in LICENSES.md §3.
  - Spec: R-L2.
- **Platform libraries (R-L1 reading):** some libraries are loaded from the operating system and not shipped.
  On Linux these are libwebkit2gtk-4.1 and GTK 3 (LGPL), ALSA (LGPL), FreeType (used under its FTL option),
  fontconfig, the X11 libraries and libstdc++ / libgcc. The C++ runtime is linked under the GCC Runtime Library
  Exception, as for every C++ program on Linux; that is not GPL code linked under GPL terms. LICENSES.md §2
  lists them. Spec: R-L1.
- **Bundled npm packages:** of the 19 npm production packages, only `svelte` and `clsx` reach `ui/dist`, as
  measured from a source-mapped build. The others are Svelte's compiler dependencies. All 19 are listed.
  Spec: R-L4.

### Branding check (R-L5, AC-L5.1)
- `tools/check_branding.py` matches the five R-L5 words as case-insensitive substrings (so "CX-3" never matches
  "VTX-3").
  - Sources: every file on disk under `ui/src/` and `plugin/`, tracked or not.
  - Built metadata, with `--build-dir`: inside every `*_artefacts` directory, each `Info.plist`, `PkgInfo`,
    `moduleinfo.json`, `*.entitlements`, `*.plist`, `*.rc`, `desktop.ini`, and JUCE's `Info.txt` / `Defs.txt`
    (the compile definitions holding the plugin name, company, description and codes). UTF-16 files are decoded
    by their byte-order mark.
  - A build directory without any metadata file is an error, so a wrong path cannot pass.
  - ctest passes `VTX3_BUILD_DIR` when `VTX3_BUILD_PLUGIN` is on.
  - The AC-L5.1 test also plants a word in `ui/src` and in `plugin/` of a copy and expects a failure.
  - Spec: R-L5, AC-L5.1.

### README (§15.1)
- The README documents prerequisites per OS, the core build, the plugin build (`build-plugin/`, the
  default of `tools/run_pluginval.sh`), the WASM tests, `web/build.sh` and `npm run web`, the UI, e2e, licence
  and branding checks, the benchmarks, the state locations (R-D2) and the `COPY_PLUGIN_AFTER_BUILD` install
  folders.
- The manual WASM command list gained `printf '{"type":"commonjs"}' > build-wasm/package.json`, as
  `tests/run_wasm_tests.sh` already does. Without it, Node refuses the CommonJS test runner below the root
  `package.json`'s `"type": "module"`.
- `docs/STATE.md` exists (Panel slice); `docs/LICENSES.md` is new.
- Spec: §15.1.

- Benchmark (§9.1, AC-N1.1): `tools/bench/bench.cpp`, CMake target `vtx3_bench` (option `VTX3_BUILD_BENCH`,
  default = `VTX3_BUILD_TESTS`, so it is built with the tests; it links the release core `vtx3_core`).
  `tools/bench/run_bench.sh [native|wasm]` builds and runs it natively (build/) and with emcc under Node
  (build-wasm-bench/, `-O3 -msimd128` as the web build, tests off so no Catch2 fetch). Load: Dual, 20 keys
  per manual (keys 1, 4, ..., 58 on channels 1 and 2), all 18 drawbars 8, P4 and P3 on, OD 127, RO on, Stereo,
  48 kHz, otherwise INIT; 10 s in 128-sample blocks, each of the 5 runs from prepare(); it reports the median
  as % of real time and microseconds per 128-sample block and exits 1 if native >= 15 % or WASM >= 50 %
  (`--limit` overrides, `--runs`, `--seconds`). Measured on the Apple M4 Max of this build (other agents
  building at the same time, load average about 6): native 3.86 % of real time, 103 us per block; WASM
  (Node 24.19 from emsdk) 4.17 %, 111 us per block; an x86_64 (SSE2) build of the benchmark run under
  Rosetta 2: 4.71 %. Before the S8 speed-ups the native figure was 9.24 %. The CI job compares against the
  §9.1 limits on `ubuntu-24.04`. Spec: §9.1, AC-N1.1.

## Final verification (S14)

- **Linux checks from macOS: `tools/linux-docker-check.sh`** (README "Linux tests in Docker"). It runs the README's
  Ubuntu 24.04 commands in `ubuntu:24.04` pinned by digest, as `linux/amd64` like the GitHub runners (Docker
  Desktop on Apple silicon emulates it with Rosetta), on a copy of the working tree without ignored files, with
  the README's packages plus clang, curl, unzip and Node 22.23.4 (nodejs.org, SHA-256 pinned). Steps: `core`
  (GCC), `core-clang`, `plugin` (plugin build, plugin ctest and pluginval VST3 under `xvfb-run -a`). The copy is
  indexed with `git add` and JUCE as a gitlink, because the licence and branding checks read `git ls-files`.
  The image is `docker/Dockerfile`, built and tagged by `tools/docker-image.sh`.
  No benchmark runs there: numbers under emulation say nothing about a runner. Spec: KICKOFF "Operating systems
  you are not running on", AC-B1, AC-E1.3, AC-PL1.
- **Plugin builds in Docker for Linux hosts: `tools/docker-build.sh`** (README "Linux: build in Docker"). It uses the
  same image but keeps its output: the repository is bind-mounted and the container runs as the host user, as in
  AudioPluginsTemplate's `scripts/docker-build.sh`. A build directory (`build-docker/`) and `node_modules` of its
  own keep it apart from native builds. The container's `COPY_PLUGIN_AFTER_BUILD` install is lost with the
  container, so the script installs the VST3 into the host's `~/.vst3` itself. Spec: §9.3, §15.1.
- **Portability fix (Linux): the release core is position independent.** The first Linux plugin build failed
  to link the VST3 (`VTX-3.so`): `libvtx3_core.a` was compiled as PIE (Ubuntu's GCC default), and a shared object
  cannot use its PC-relative references to default-visibility symbols ("relocation R_X86_64_PC32 ... recompile
  with -fPIC"). macOS (PIC by default) and Windows (DLLs) never showed it. `core/CMakeLists.txt` now sets
  `POSITION_INDEPENDENT_CODE ON` on `vtx3_core` and `vtx3_core_test` for every native build (not Emscripten),
  so the tests, the benchmark and the plugin run the same code. It changes addressing only, no floating-point
  operation: the AC-E1.3 goldens and every determinism hash still match with it (macOS arm64 and x86_64, Linux
  GCC and clang). Spec: §9.2, AC-B1, AC-PL1.
- **Ubuntu packages:** the README list gains `curl` and `unzip`, which `tools/run_pluginval.sh` needs to fetch and
  unpack pluginval; the GitHub runner images have both, so `ci.yml` is unchanged. Spec: §15.1.
- **Web-only files stay out of the desktop UI bundle.** `web/build.sh` writes `vtx3-core.js`, `vtx3-core.wasm`
  and the page modules `vtx3-web*.js` into `ui/public/`, and Vite copies them into the root of `ui/dist`, so a
  plugin built after a web build embedded them. `plugin/CMakeLists.txt` passes a regular expression for them
  (root-level `vtx3-core.*`, `vtx3-web*.js`, `*.wasm`, `*.wasm.map`) to `pack_ui.cmake`, which leaves them out;
  the AC-SC3 plugin test checks that none of them is served. Spec: §9.4 (desktop UI loading), §15.2.
- One GCC 13 warning remains in first-party code, harmless: `-Wtype-limits` in `core/organ/probe.cpp` (a defensive
  `>= 0` on an enum with an unsigned underlying type, test build only). GCC also reports `-Wdangling-reference` in
  JUCE's `juce_LookAndFeel_V2.cpp`, a false positive (the reference points into the message box options, not into
  the temporary `Span`); JUCE stays unmodified. Clang does not report the first.

## Spec conflicts

Every `CONFLICT:` entry above, collected here (KICKOFF "When something is unclear": the more specific part wins;
R, S and C values and the §7 formulas never change).

- **The rotary speed button's legend** (§5.2 against the R-P3 example). §5.2, a rule table, names it the
  "SLOW/FAST button"; the R-P3 example shows `SPEED: FAST`. A rule wins over an example, and a button's legend
  is its printed text (§2), so the button prints `SLOW/FAST` and that is its ARIA name; the core's button
  strings (tooltip) are `SLOW/FAST: SLOW` / `SLOW/FAST: FAST`. The host value strings of `rot_fast` stay the
  Choice names `SLOW` / `FAST` (R-P3). Full entries: "Panel model, MIDI, text, files, state" (`CONFLICT: the
  rotary speed button`) and "UI", "Names, roles, Tab order (R-U3)". Spec: §2, §5.2, R-P3.

No other conflict between spec parts was found. Values the spec itself flags as uncertain (the click one-shot's
6.5 ms against the printed 4 ms, the overdrive's small-signal gain of -1.8 against -2, since v1.3 only at OD 127) are §15.4 follow-ups,
not conflicts: the (R) and (C) values are used as specified.

## Retuned (D) constants

Every `RETUNE:` entry above, collected here (KICKOFF: only (D) constants are retuned, by the smallest change
that passes, and each with its old value, new value and reason).

- **`CLICK_AMP_V`** (`kClickAmpV`, `core/organ/constants.h`, D, R-E9): **0.15 V -> 0.271 V -> 0.206 V**, the
  retune R-E9 names as expected, then again after the v1.3 overdrive pot law (see "Owner changes" below).
  - Second retune (2026-11-30): with OD 0 now linear (gain -2, no compression) 0.271 V measured 0.81197 V.
    Smallest change from 0.271 V that passes at 0.001 V resolution: **0.206 V -> 0.617217 V** (passes),
    0.207 V -> 0.620213 V (fails). The Engine A determinism hash (CLICK) was re-pinned with it.
  - Reason: AC-E9.1 requires the mean peak-to-peak of the first 200 bursts after `prepare()` at the output node
    (KC 127, OD 0, tone flat, rotary off, volume 127, 48 kHz, one key-down per 100 ms) to be 0.60 V +- 0.02 V.
    With 0.15 V it measured 0.3554 V: the overdrive stage (small-signal gain -1.818 at OD 0, compressing as
    its diodes conduct) and the decimator's band limit (the 4 f_s white noise is cut at f_s / 2) change the
    burst's peak-to-peak.
  - Choice: the smallest change that passes at 0.001 V resolution (KICKOFF, preface). Measured by the AC-E9.1
    test with the constant in place: 0.270 V -> 0.578285 V (fails), **0.271 V -> 0.580046 V** (passes),
    0.272 -> 0.581805, 0.273 -> 0.583563.
  - Superseded: the S8 value 0.282 V (0.59934 V), the 3-digit value nearest the band centre, taken on the
    orchestrator's first brief; replaced in S14 because it was not the smallest change.
  - Consequences: the AC-E9.1 level test runs in the default suite; the Engine A determinism hash (which
    includes CLICK) and the 16 AC-E1.3 golden hashes were re-pinned; native arm64, x86_64 under Rosetta, WASM
    and Linux GCC / clang give the same hashes. No other constant changed.
  - Full entry: "Engine (core/organ)", `RETUNE: CLICK_AMP_V`. Spec: R-E9, preface (precedence), AC-E9.1.

## Owner changes

Changes the spec owner decided after the build (each one also changes `SPEC.md`, whose version line names it).

- **SPEC v1.3, R-E10 overdrive pot law (2026-11-30): OD 0 is a clean stage.** What: the 1 MOhm B pot is now a
  voltage divider from the stage output Y to ground whose wiper feeds the anti-parallel diodes (R_p, Y to
  wiper, = 1 MOhm x (1 - OD/127); alpha = 1 - R_p / 1 MOhm); before, R_p was a rheostat in series with the
  diodes. Same (S) parts; only the (D) topology changed. Why: with the series topology R_p could not exceed
  1 MOhm, so the diodes (I_s 2.52 nA, n 1.752) conducted at ordinary mixer levels even at OD 0. Measured at
  OD 0, volume 100, as the residual of Y against its best linear fit: one key of the INIT registration -27 dB
  (about 4.5 %), a triad -22.6 dB, six keys -22.3 dB, eight keys on all drawbars -24.5 dB; a constant grit the
  owner heard as "distorted at overdrive 0". Nothing in the (R)/(S) record says the hardware distorts at its
  minimum setting: the topology, the diode parameters and the absolute signal level (A_S) are all (D).
  Effects: small-signal gain -2.000 / -1.897 / -1.800 at OD 0 / 64 / 127 (was -1.818 / -1.809 / -1.800);
  OD 0 is Y = -2 X exactly below the clip (new test "R-E10 OD 0 is linear"); OD 127 is unchanged bit for bit;
  AC-E10.1's reference solution and expected gains follow the new equations; `CLICK_AMP_V` retuned to 0.206 V
  (above); re-pinned: the 16 AC-E1.3 goldens, the three Engine B parity hashes, the Engine A determinism hash.
  The new hashes were produced natively with GCC 16 and agree with clang and with the WASM test build under
  emcc 7.0.1 (all 126 test cases pass); a run with the pinned emcc 6.0.13 is still to be confirmed. Side effect: the old OD-0 compression also hid the
  gain staging's headroom; at OD 0 eight keys on 888888888 (X peak 2.29 V) now reach the +-4.5 V stage clip and,
  at volume 100, the engine's +-1.0 output clip. Ordinary registrations stay well below it (INIT triad: output
  peak 0.40). Spec: R-E10, AC-E10.1, R-E9, AC-E9.1, §15.4.
- **SPEC v1.4, soft op-amp rails (R-E10) and output knee (R-E12) (2026-11-30).** What: one shape, linear up to
  a knee start a, then y = |v| - (|v| - a)^2 / (4 w) up to |v| = a + 2 w, then the ceiling a + w (continuous
  slope; `core/organ/rail.h`). Op-amp rail: a = 3.5 V, w = 1 V, ceiling 4.5 V, on the overdrive output
  (replacing its hard clip) and, new, on the tone-control output, both at the voice rate before the decimator,
  so the saturation stays alias-free. Output knee: a = 0.85, w = 0.15, ceiling 1.0, replacing the hard clip at
  the host rate. Why: the owner asked for overloads to behave like the analog circuit, not like a digital clip.
  The hardware's op-amps saturate softly at their swing; the tone-control stage had no limit at all, so a bass
  boost on a loud signal grew far past the rails and only the digital clip stopped it. A dynamic (tape-style)
  compressor was considered and not taken: it adds memory and pumping on sustained chords and is not part of
  the instrument. Cascade: both stages use the same rails, so a signal near 4.5 V is rounded again by the
  tone-control stage even at flat settings, as two op-amps in series would. Below the knees nothing changes
  bit for bit. New tests: `tests/engine/test_b_rails.cpp`.
  Output scaling 0.5 -> 0.25 per volt (`kOutputPerVolt`, D, -6.02 dB), decided with it: at 0.5 per volt the
  rail-limited 4.5 V mapped to 2.25 x full scale, so the digital ceiling, not the rails, limited loud playing
  (slot 6 "PERC" on the four-key golden chord at volume 100: 3.55 V at the overdrive output, barely into the
  rail's knee, but 1.40 x full scale at the output, flat at 1.0). At 0.25 per volt 4.5 V maps to 1.125, inside
  the output knee, so with the rotary off the rails limit; the knee catches rotary peaks. Every level at the
  engine output is 6 dB lower (INIT triad peak 0.20, was 0.40); levels in volts inside the engine, and so
  AC-E9.1, are unchanged. Re-pinned: all 16 AC-E1.3 goldens and the three Engine B parity hashes; the Engine A
  hash is unchanged. GCC 16, clang and the WASM test build (emcc 7.0.1) give the same hashes (129 test cases).
  Spec: R-E10, R-E12, AC-E12.1, §15.4.

- **SPEC v1.5, product name (2026-12-22): VCX3 is now VTX-3.** Why: the old name contained the name of the
  modelled instrument. No behaviour changed.
  - "VTX-3" wherever a person reads the name: wordmark, page title, notices, plugin and bundle names, the state
    folder and the bank export name. `VTX3` / `vtx3` in identifiers, CMake targets, file extensions (`.vtx3`,
    `.vtx3bank`), the JSON format key, the IndexedDB name, `BUNDLE_ID`, `PLUGIN_CODE` (`Vtx3`) and the state magic.
  - No migration: files, saved states and host projects made under the old name do not load. The product had not
    been released.
  - Unchanged: the click noise seed 0x56435833 (R-E14), because every golden hash depends on it.
  - The AC-SC1 baselines `chromium-linux/single-*.png` were regenerated in the pinned Playwright image. The
    `chromium-darwin/` baselines followed with SPEC v1.6 (below).

- **SPEC v1.6, panel after the hardware (2026-12-22): layout and look follow the owner's photo of a real panel.** Why:
  the owner asked for it. The photo shows the control block of a one-manual instrument; it is not in the repository
  (R-L2). This entry supersedes "Layout and look", the font and the theme-token notes under "UI".
  - From the photo: the two plates with the step between them; six small and two large knobs and their places; legends
    `PERCUS VOL`, `PERCUS DECAY`, `PRESET` (bracket), `DRAWBARS`, `ROTARY EFFECT`, `ON`, `FAST`; ticks without numbers; black
    shafts with white numbers; grey and ivory caps and switches; round LEDs; walnut lid, cheek and rail.
  - Inferred (not in the photo): everything specific to Dual (the second set of drawbars, its selector, the `UPPER` /
    `LOWER` brackets, the rotary switches at the far right), the right cheek, the small wordmark, the registration bar on the lid, and the overlays, which only take the new colours and font.
  - Left out: `POWER OFF` at the VOLUME knob (there is no such function) and all manufacturer lettering (R-L5).
  - Drawbar drag is 20 px per position (was 30, R-U1), because the drawn travel is now 160 px and the cap has to stay
    under the pointer. Wheel, keys and typed entry are unchanged.
  - Printed text and names now differ: `ON` / `FAST` / `DRAWBARS` keep the names `ROTARY ON` / `SLOW/FAST` / `DRAWBAR` for
    ARIA and for the core's tooltips, so neither the core nor the bridge changed. The centre marks of BASS and TREBLE
    are gone; the middle tick marks the centre.
  - Tab order (R-U3): registration bar, upper plate, lower plate; the selectors read I, II, III, DRAWBARS as printed.
  - Font: Arimo 500/600 (latin subsets copied unmodified from @fontsource/arimo 5.3.1, SIL OFL 1.1) replaces Barlow
    Condensed, because the panel is lettered in a wide grotesque. Oswald stays for the wordmark.
  - Tokens: `--cap-brown` became `--cap-grey`; `--knob-rim` and `--button` are gone.
  - Width by mode (the owner's follow-up: the name took too much space in Single): the canvas is 852 px wide in Single and
    1400 px in Dual, and the first version's walnut area with a large wordmark is gone. This supersedes "Zoom" under
    the plugin notes where it names 700 x 240 ... 2800 x 960: the limits are now 50 ... 200 % of the mode's canvas.
    `WindowScale` stays a scale, so saved states keep working; the same scale means the same control size in both modes.
  - Hosts: the editor asks for its new size like for a zoom percentage. 500 ms later it compares itself with its
    parent; if it was given less, it takes the parent's size and the page letterboxes. Sizes that arrive in those
    500 ms are the host's answer, not a resize by hand. An AU host's refusal cannot be seen this way (JUCE's AU view
    follows the editor), so there the panel could be cut off until the window is reopened.
  - Overlays are 820 px wide in Single; notices in the narrower registration bar take up to two lines.
  - The AC-SC1 baselines in `chromium-linux/` were regenerated in the pinned Playwright image. Those in
    `chromium-darwin/` were regenerated on GitHub's `macos-15` runner (Apple silicon), in a temporary CI job. No CI job
    compares against them; if another Mac renders text differently, regenerate them there (README).

- **SPEC v1.7, AudioPluginsCore and its aliasing limit (2026-12-22).** What: the build is based on the owner's
  AudioPluginsCore, pinned in `cmake/Versions.cmake` as in AudioPluginsTemplate. It decides the JUCE, Catch2 and
  pluginval versions; the JUCE submodule is gone. Its aliasing meter checks the finished plugin (AC-E1.5,
  `tests/aliasing`) and its pluginval test (strictness 10) runs in `ctest`. Why: the owner asked for the template's
  aliasing checks and thresholds, and for one place that pins JUCE for all plugins.
  - **The limits differ.** SPEC had two: each single alias <= -70 dB for a generator tone (AC-E2.4, 20 Hz-20 kHz, at
    the voice rate) and <= -60 dB for the overdrive (AC-E10.2). The core's is -90 dB for the sum of everything that
    is not a harmonic, from 0 Hz to f_s/2, at the plugin output. AC-E2.4 and AC-E10.2 stay: they check stages.
  - **Steeper decimator (R-E1).** With the old stop band from f_s - f_pass, 26 of 370 sampled notes at each setting
    (27 with bass and treble at 127) missed -90 dB, the worst at -28 dB (7464 Hz at 44.1 kHz). In all of them the
    strongest alias lay between 20 kHz and f_s/2, where R-E1 allowed it. With the stop band from f_s/2 every
    sampled note is at or below -105 dB. Cost: latency 69 instead of 35 samples at 44.1 kHz (1.6 ms) and 39 instead
    of 20 at 48 kHz (0.8 ms), reported to the host, and twice the filter's work. The passband to f_pass is still
    flat within 0.1 dB. Re-pinned: the 16 AC-E1.3 goldens and the three Engine B parity hashes; GCC 13 and
    emcc 6.0.13 give the same hashes. AC-E1.1's guard that its impulse is audible at all went from 0.05 to 0.02,
    because the lower cutoff makes the centre tap smaller (0.044 at 96 kHz).
  - **Not covered by AC-E1.5:** several drawbars at once and the rotary effect. Tones of different divider chains
    and the rotary's sidebands are not harmonics, so the meter would count wanted sound as aliasing.
  - **Kept from VTX-3 instead of the template:** its own `juce_add_plugin` block (the core's `add_template_plugin()`
    has no web-view editor or custom standalone, and other formats and bundle IDs), its CI rule (nothing on pushes to
    development branches), and C++17 for VTX-3's code (only `VTX3Tests` is C++20). The template's weekly sync is not
    set up, because it would overwrite the CI workflows.
  Spec: R-E1, R-L2, AC-E1.5, §14.

- **SPEC v1.8, "Top filters" (2026-12-22): a gentler alternative for keys 42-61 of 5 1/3' and 2 2/3'.** What: a setting,
  Original (default) / Gentle, in the Settings overlay (`Param::TopFilters`, bridge key `top_filters`). Why: the owner
  heard the tone of these footages change from F4 (MIDI 77) up and preferred it weaker, but wanted the original kept.
  - **Original is right.** The engine renders exactly what R-E4 to R-E6 say. The owner had the values compared with the
    service manual: the tone ranges, F9 and F10, and the input resistors 100 kOhm and 200 kOhm are as transcribed. The
    cause is that the keyer chip joins its last two tone groups (S21 + S23, S10 + S11), so one filter has to pass 20
    tones. At key 42 the third harmonic, relative to the fundamental, rises from -45.6 to -13.7 dB on 5 1/3' and from
    -44.4 to -18.1 dB on 2 2/3'; the other octave steps of these footages end at -23 to -31 dB.
  - **Gentle** keeps the two groups apart (R-E4a), with filters the instrument already uses for these octaves. The third
    harmonic at key 42 becomes -23.2 dB and -29.8 dB. The price is a second, similar step at key 55. The resistors
    (200 kOhm twice, 220 kOhm twice) are chosen so that the level continues that of key 41; two times 200 kOhm in
    parallel is also the 100 kOhm of bus 5, so on 5 1/3' the coupling corner is really unchanged. On 2 2/3' it is
    defined as unchanged (117 Hz, far below these keys).
  - **Implementation:** `core/organ/top_split.{h,cpp}`, between the fixed filters and the summers. On Original it neither
    computes nor writes anything: every golden and parity hash is unchanged. The wide filters keep running on Gentle, so
    switching back needs no settling. The probe points Bus and FilterOut show for bus 5 the joined bus and the
    replaced (weighted) sum.
  - **State:** version 2 appends the setting (`docs/STATE.md`); version-1 states and existing DAW projects load
    unchanged. A build older than v1.8 loads a new state and ignores the setting. It is not a host parameter: the 32
    of §4.6 stay as they are.
  - The AC-SC1 baseline `chromium-linux/settings.png` was regenerated in the pinned Playwright image (one more row).
    `chromium-darwin/settings.png` still shows the old overlay until it is regenerated on a Mac (README); no CI job
    compares it.
  Spec: §4.4, §4.7, §5.5, R-E4a, AC-E4.4 to AC-E4.6.
