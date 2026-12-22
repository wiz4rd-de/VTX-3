# VTX-3 final report

The state of branch `develop/vcx3` on 2026-11-11. `SPEC.md` is the specification, `KICKOFF.md` the brief, and
`DECISIONS.md` the full text of every decision summarised in section 7.

## 1. What was built

- **`vtx3_core`**: a C++17 static library with no JUCE dependency. The organ is modelled structurally:
  - one master clock (2 000 240 Hz) and the twelve top-octave divisors of R-E2, with octave dividers down to tone 0;
  - the key scan at 2.6 ms frames;
  - the harp lookup key → tone → bus (`core/organ/harp_table.h`), 45 fixed filters and the footage summers;
  - the drawbar mixer for the upper and lower manuals (Single / Dual), percussion and key click;
  - the 4× voice-rate decimator, the diode overdrive, the shelving tone control, the two-rotor BBD rotary effect and
    the output stage.

  Every (D) constant is in `core/organ/constants.h`. The library also holds:
  - the deterministic maths of R-E14 (`dmath`);
  - the panel model (registrations, the 64-slot bank, EDITED/CLEAN, MIDI routing, CCs and programs);
  - the R-P3 text formatting and parsing;
  - the `.vtx3` / `.vtx3bank` reader and writer, the state blob (`docs/STATE.md`), the UI bridge protocol and the
    embedded default bank;
  - the lock-free command and event queues, and the §9.4 test interface (`vtx3_core_test`).
- **Plugin and standalone** (`plugin/`, JUCE 9.0.5):
  - VST3, AU (macOS) and a custom standalone app;
  - a `WebBrowserComponent` editor serving the UI bundle embedded in the binary;
  - 32 host parameters (§4.6) and 64 programs;
  - the standalone writes its own `state.bin` and uses JUCE's device selector.
- **Web build** (`web/`): the same core plus `web/worklet.cpp` compiled with emcc 6.0.13 into a Wasm Audio Worklet
  module. `npm run web` serves it on `http://localhost:5173` with COOP/COEP. State lives in IndexedDB, MIDI comes from
  Web MIDI, and the start card and problem screens follow §5.6.
- **UI** (`ui/`): Svelte 5 + TypeScript, one bundle for every build. It holds the front panel, the registration
  manager, Settings, Service and the computer keyboard (`ui/src/keyboard.ts`).
- **Tests and tooling:**
  - Catch2 core suite (native and WASM), plugin tests with the real `AudioProcessor`, Vitest and Playwright e2e
    (Chromium, WebKit);
  - licence and branding checks (`tools/check_licences.py`, `tools/check_branding.py`) and the benchmark
    (`tools/bench`);
  - `tools/run_pluginval.sh`, `tools/linux-docker-check.sh` and `tests/e2e/linux-docker.sh` (Linux checks in Docker
    from macOS);
  - CI (`.github/workflows/ci.yml` on pull requests into `main`, `smoke.yml` after a merge).
- **Docs:** `README.md`, `docs/ARCHITECTURE.md`, `docs/STATE.md`, `docs/LICENSES.md`, `DECISIONS.md` and `PLAN.md`.

## 2. How to run it

All commands are in `README.md` and run from the repository root:

| Section | What it covers |
| --- | --- |
| Requirements | packages per OS |
| Sources | `git submodule update --init --depth 1` for JUCE |
| Core library and tests | `cmake`, `ctest` |
| Plugin and standalone | build, `ctest`, `tools/run_pluginval.sh` |
| WASM tests | `tests/run_wasm_tests.sh` |
| Web build | `web/build.sh`, `npm run web` |
| UI checks and tests | `npm run check`, `npm test`, … |
| End-to-end tests | `npm run test:e2e` |
| Linux tests in Docker | `tools/linux-docker-check.sh`, `tests/e2e/linux-docker.sh` |
| Licence and branding checks | the two `tools/check_*.py` scripts |
| Benchmarks | `tools/bench/run_bench.sh` |

Every §13 criterion is an automated test with its AC ID in the name. All 90 AC IDs of §13 occur in the test sources.

## 3. Test results (per OS actually run)

Code state: `9117ba8` (after the `CLICK_AMP_V` retune). The desktop runs used fresh clones with the README commands.

**macOS 26.3, Apple M4 Max**:
- Toolchain: Xcode 26.5, Apple clang 21.0.0, CMake 4.4.5, Ninja 1.13.2.
- Build: universal `arm64;x86_64`, macOS 13.0 target. `lipo` shows both slices for every binary.

| Suite | Result |
| --- | --- |
| `ctest` of the plugin build | **163/163 passed**: 131 core cases, 27 plugin tests, 2 lints (determinism, real-time), AC-L1.1, AC-L4.1, AC-L5.1 |
| Core suite, arm64 | 131/131 cases, 3 600 465 assertions |
| Core suite, x86_64 slice under Rosetta 2 | 131/131 cases, 3 600 465 assertions |
| Plugin test binary | 27/27 cases, 858 assertions |
| `ctest` of the core-only build (`build/`) | 136/136 passed |
| pluginval 1.0.4, strictness 5 (AC-PL1) | VST3 passed; AU passed (its auval run exited 0) |
| Standalone launch check (`VTX3_STATE_DIR`, `VTX3_LAUNCH_CHECK_MS`) | passed, see below |
| `tools/check_licences.py`, `tools/check_branding.py --build-dir build-plugin` | passed |

The standalone launch check:
- The window and web view opened and the UI connected.
- About 550 blocks rendered to the default CoreAudio output (48 kHz, 512 samples per block).
- `state.bin` was written (2841 bytes) and the app exited with code 0.
- A relaunch read the saved state with no `state.bad`.

**WASM** (emcc 6.0.13, Node 22.23.4, on macOS, 14 shards): **125/125 cases passed**, 3 600 375 assertions. §13
excludes six `[native]` cases:
- AC-E14.1 (2 cases);
- AC-E14.2 (2 cases);
- the threading foundation test;
- the AC-E1.3 flush-to-zero variant.

**Linux: Ubuntu 24.04.5 amd64 in Docker** (`tools/linux-docker-check.sh`):
- Image: `ubuntu:24.04` pinned by digest, run under Rosetta emulation on the Mac.
- Toolchain: GCC 13.3.0, clang 18.1.3, CMake 3.28.3.

| Step | Result |
| --- | --- |
| Core with GCC 13.3, full `ctest` | **136/136 passed** |
| Core with clang 18.1, full `ctest` | **136/136 passed** |
| Plugin (webkit2gtk-4.1) build, `xvfb-run -a ctest` | **162/162 passed**: 131 core, 26 plugin, 2 lints, 3 AC-L |
| pluginval 1.0.4 VST3, strictness 5, under xvfb | **passed**, editor tests included |

**Cross-platform determinism:** the 16 AC-E1.3 golden hashes and the Engine A, Engine B and tone-generator
determinism hashes are identical in every build run:
- macOS arm64;
- macOS x86_64 (Rosetta);
- WASM;
- Linux GCC and Linux clang.

**Web and UI**:
- Platforms: the Linux container `mcr.microsoft.com/playwright:v1.65.0-noble` (pinned, `linux/amd64` under emulation)
  and macOS.
- Playwright, Chromium and WebKit, the same counts on each:

| Run | Linux container | macOS |
| --- | --- | --- |
| Dev server | 103 passed, 9 skipped, 0 failed | 103 passed, 9 skipped, 0 failed |
| Production bundle (`npm run preview`) | 103 passed, 9 skipped, 0 failed | 103 passed, 9 skipped, 0 failed |

- The 9 skips are AC-SC1 in WebKit: §13 makes AC-SC1 a Chromium-on-Linux criterion.
- Vitest: 89/89 passed.
- `npm run check`, `npm run check:web`, `npm run check:dist` (AC-SC3) and `npm run test:contrast` (AC-U3.1): passed.
- The 9 AC-SC1 Chromium-on-Linux baselines are committed and were inspected.
- §6 walkthrough: about 68 scripted screenshots in Single and Dual mode, inspected.
- Fixes made during the web verification:
  - the AudioContext is held suspended until the start gesture (WebKit on Linux started it early; new AC-SC2 test);
  - the F-7 5 s test now changes the value monotonically;
  - the AC-F5.1 export-name check is exact (WebKit on Linux turns spaces in download names into `_`; Chromium turns a
    leading space into `_`);
  - new tests for the R-P3 button tooltips and the drawbar law, and for program changes in both modes.

**Fixes made during the final native verification**:
1. **Linux VST3 link failure.** `libvtx3_core.a` was built as PIE, and a shared object cannot use PIE code. Both cores
   are now built position-independent (`core/CMakeLists.txt`). This changes addressing only, so no hash changed.
2. **Web-only files in the desktop bundle.** The WASM core and page modules that `web/build.sh` puts into `ui/public/`
   are no longer embedded in the desktop UI bundle (`plugin/CMakeLists.txt`).
3. **Missing Ubuntu packages.** The README's package list gains `curl` and `unzip`, which `tools/run_pluginval.sh`
   needs.
4. **`CLICK_AMP_V`** was retuned to the smallest passing change (section 6).

## 4. Benchmarks (§9.1, AC-N1.1)

The load is the §9.1 benchmark: Dual mode, 20 keys per manual, all drawbars at 8, percussion on, OD 127, rotary on,
Stereo, 48 kHz, 10 s, median of 5 runs. It ran on the Apple M4 Max with other agents' builds running (load
average 6–8).

| Build | % of real time | µs per 128-sample block | Limit |
| --- | --- | --- | --- |
| Native arm64 | 3.79 % | 101.09 | 15 % |
| WASM (`-O3 -msimd128`), Node 22.23.4 | 4.16 % | 110.85 | 50 % |
| Native x86_64 under Rosetta 2 (reference) | 4.68 % | 124.79 | 15 % |

All three builds end on the same last-block energy (3.66436), so they render identical output.

## 5. Criteria not run, and why

- **Windows (all of it):** the MSVC build, `ctest`, pluginval for the VST3 (AC-PL1), the AC-E1.3 goldens on Windows
  and AC-B1 on Windows. There is no Windows machine here, and no remote exists, so the `windows-2022` CI leg never ran.
- **CI as a whole:** no git remote is configured, so `ci.yml` and `smoke.yml` never ran. Every result above is local.
- **§9.1 / AC-N1.1 on a GitHub `ubuntu-24.04` runner:** only the macOS numbers above exist. Linux was only emulated,
  so no Linux benchmark was taken.
- **AC-SC1 and the Linux e2e criteria on a native x86_64 Linux machine:** they ran in the Playwright container under
  Rosetta emulation, not on a CI runner.
- **AC-S3.3 timing in WebKit:** under emulation one run saw 130 ms against the 100 ms limit. It is passing now, but it
  is timing-sensitive on a slow host.
- **AC-B1 "the emcc build on Ubuntu":** the WASM suite and `web/build.sh` ran on macOS with the same pinned emcc; on
  Ubuntu only in CI. The web build's output was used in the Linux container.
- **pluginval's "vst3 validator" sub-test:** skipped on macOS and Linux, because no Steinberg validator path is set
  (the same in CI).
- **One plugin test on Linux:** "Zoom (SPEC 4.4): the editor applies a selected percentage, a manual resize selects
  Fit, reopen at last scale" is compiled out on Linux, because WebKitGTK cannot run inside the test executable.
  pluginval's editor tests do open the Linux editor.
- **Signing and notarisation:** the CI steps exist but are skipped without their secrets.

## 6. Retuned (D) constants

| Constant | Old | New | Reason |
| --- | --- | --- | --- |
| `CLICK_AMP_V` (`kClickAmpV`, R-E9) | 0.15 V | **0.271 V** | see below |

- **Requirement:** AC-E9.1 needs a mean peak-to-peak of 0.60 V ± 0.02 V over the first 200 bursts at the output node.
  With 0.15 V it measured 0.355 V, because the overdrive (small-signal gain −1.818) and the decimator's band limit
  reshape the burst.
- **Choice:** 0.271 V is the smallest passing change at 0.001 V resolution (KICKOFF and preface precedence rule). It
  measures 0.580046 V; 0.270 V measures 0.578285 V.
- **Superseded value:** 0.282 V (0.59934 V), an earlier value nearest the band centre.
- **Hashes:** the 16 AC-E1.3 golden hashes and the Engine A hash were re-pinned. No other constant was retuned.

## 7. DECISIONS.md, one line per entry

The full text of each entry is in `DECISIONS.md`.

#### Toolchain and pinned versions
- All work is committed on `develop/vcx3`; `main` is left for the owner to merge into (never commit on the default branch). KICKOFF "Setup".
- JUCE 9.0.5 (tag `9.0.5`, commit `d60b7a78030661574a615b586d9325ba7a7fa7dd`), latest 9.x on 2026-11-11, as unmodified submodule `third_party/JUCE`. R-L2.
- Test framework: Catch2 v3.9.1. §14.
- emsdk / emcc pinned to 6.0.13, because the AC-E1.3 WASM goldens depend on it. §14, §15.2.
- Catch2 v3.9.1 is fetched by CMake `FetchContent` (tag `v3.9.1`, shallow) at configure time; nothing is vendored. §14.
- CMake >= 3.25 with Ninja, Release by default; `VTX3_BUILD_TESTS` ON, `VTX3_BUILD_PLUGIN`/`VTX3_BUILD_WEB` OFF; plugin option adds JUCE (EXCLUDE_FROM_ALL) and `plugin/`. §14, §15.1.
- Core, test and golden sources are globbed with `CONFIGURE_DEPENDS` (goldens embedded in the test binary) so parallel slices add files without editing CMake. §14.
- R-E14 flags (`-ffp-contract=off`, no fast-math family, `-fsigned-zeros`, MSVC `/fp:precise`, 32-bit x86 SSE2) apply to `vtx3_core`, `vtx3_core_test` and the test binary (Apple clang FMA mismatch).
- WASM test build: same `vtx3_tests` sources with emcc 6.0.13 under Node, legacy Wasm exceptions for tests/Catch2; `tests/run_wasm_tests.sh` runs parallel shards with `--order lex`. §13, §15.2.
- Determinism lint CTest `tests/check_determinism.cmake` fails on platform math other than sqrt/fabs/floor/ceil/trunc/fmod and on `long double` in `core/` (dmath excluded). R-E14.
- One list of every pin: JUCE 9.0.5, Catch2 v3.9.1, emsdk 6.0.13, Node 22.23.4 in CI, exact npm (svelte 5.57.3, vite 8.3.7, Playwright 1.65.0), WebView2 1.0.3485.44, pluginval v1.0.4, SHA-pinned actions, digest-pinned Docker images.


#### Engine (core/organ)
- `core/organ/dmath.{h,cpp}` implements all needed transcendentals from + - * / and exact ops (Cody-Waite reduction, Taylor kernels, double-double pow); error <= 2.2 ulp vs libm. R-E14, §14.
- Tone generator: exact 32.32 fixed-point top-octave counters, ripple ÷2 stages, cubic B-spline BLEP with 2-sample delay; worst alias -96 dB; output pinned by golden SHA-256. R-E2, AC-E2.4.
- Start state: at prepare() top counters start at 0 and all divider stages high (earlier samples high); a tune change sets a new delta at the frame boundary, keeping phases. R-E2.
- Double precision throughout the voice and host-rate paths; float only for the engine output. §14.
- Processing in chunks of at most 128 voice / 32 host samples, never spanning a frame boundary, sample-sequential so results are block-size independent. R-E1, §14.
- Bus summation: per-bus (tone, count) list over latched keys, summed in ascending tone order and scaled once: bus = 0.25 x sum(count x tone); count 2 for folded duplicates. R-E4.
- One key hold per (source, key) on one manual; a note-on from a source already holding the key on either manual is ignored, so its first note-off releases it. R-E3, R-M1, §8.
- Single mode does not render the lower manual (probes report silence); Single -> Dual resets the lower buses, filters, summers and mixer. R-E13.
- Test-interface injection replaces the signal at the point; capture records downstream; after the injected samples the point carries 0 until cleared. §9.4.
- Shared `core/organ/smoothers.h`: `LinearRamp` hits the target exactly after N = round(0.005 x rate); `OnePole` uses exact discretisation, snaps within 1e-6 and stops adding denorm when settled. R-E1, R-E14.
- AC-E2.2 ("no tone above 96") is checked on the tone set: the generator has exactly 97 outputs and the test interface has no tone index 97. R-E2.
- Filter A: exact cubic H(s) discretised by impulse invariance (real pole plus TDF-II biquad, `core/organ/a_design.cpp`, dmath only); worst error 0.0037 dB at 44.1 kHz. R-E5, §14.
- Filter B (F8): matched pole plus one zero for DC gain 1 and the analog Nyquist magnitude; worst error 0.091 dB at 44.1 kHz. R-E5, §14.
- Every recursive state of the fixed filters (real pole, biquads, F8) and of the summer high-pass adds ctx.denorm on each update. R-E14.
- Footage summers: u = -R_f x weighted bus sum, then a coupling high-pass by bilinear pre-warped at its corner; gains within 0.003 dB, corners within 0.3 %. R-E6, §14.
- Drawbar gains g(p) = 10^(-L(8-p)/20) via dmath::pow10, g(8)=1 and g(0)=0 exact; a law-trim change re-targets all gains with a 5 ms voice-rate ramp. R-E1, R-E7, §4.4.
- Mixes accumulate in panel order so presets are bit-identical to D with footages at 8; M = -0.33 x (gate_D D + gate_I I + gate_II II + gate_III III). R-E7, AC-E7.2.
- `tests/engine/test_a_reference.{h,cpp}` transcribe spec values independently and solve the filter node equations; AC-E5.1 compares repeated-noise FFT responses at all 45 buses. §13.
- Percussion envelope: exact exponential decay with 128 PD factors precomputed in prepare(), trigger sets e = 1, PV ramps 5 ms; measured 1/e times 0.1034/1.1237/11.103 s. R-E8, R-E1, R-E14.
- Key click gate: counter of round(0.004 x f_voice) samples loaded only when closed; CLICK = (CLICK_AMP_V x KC/127) x n; CLICK_AMP_V started at 0.15 V, later retuned. R-E9, R-E14.
- AC-E9.1 is split into a gate/burst-length plus averaged-spectrum test and an output-node level test tagged `[calibration]`; both run by default natively and under WASM. R-E9, §13.
- AC-E1.4 for KC and U3 is an Engine A test: both gains reach target after exactly 960 voice samples at 48 kHz, linear within 1e-12. R-E1.
- `tests/engine/test_a_determinism.cpp` hashes every Engine A stage output of a Dual render with ramps; hash identical natively and under WASM. R-E14.
- RETUNE `CLICK_AMP_V` (`kClickAmpV`) 0.15 V -> 0.271 V, the smallest 0.001 V step meeting AC-E9.1 0.60 +- 0.02 V (0.580046 V); supersedes 0.282 V; hashes re-pinned. R-E9.
- S8 bit-exact speed-ups (load 9.24 % -> 3.86 % on M4 Max): vectorised filters/summers via `core/organ/simd.h`, tone counter jumps, bus passes, batched overdrive Newton; goldens unchanged. R-E14, §9.1, AC-N1.1.
- Cross-platform review for AC-E1.3 goldens; fixes: embedder emits `char(0xNN)`, `.gitattributes` LF for `banks/**`/`tests/golden/**`, MSVC >= VS 2022 required, FTZ/DAZ golden test. R-E14.
- AC-E14.1: test-build `forEachState(StateVisitor&)` (`core/organ/state_visitor.h`) visits every float state; 60 s silence scans find no subnormal/NaN/Inf; native only. R-E14.
- AC-E14.2: `core/include/vtx3/rt_check.h` lock/log facility with RealtimeScope and allocation hooks; 10 s workload measured 0 allocations/locks/logs; CTest `rt_lint` guards core/. R-E14.
- AC-E14.3 is checked beyond the render: after prepare() all engine state is bit-identical to a new instance loaded with the same blob; next render and click burst match. R-E14.
- AC-E1.2 full stream `tests/engine/test_s8_determinism.cpp`: Dual, 150 000 samples at 48/44.1 kHz, every event kind; only position-stamped (`TestAccess::postAt`) commands are block-size independent. R-E1.
- AC-E1.3 goldens render from first-run state with the slot (fast variant RO 1, RF 1) applied before `prepare(48000)`; 16 hashes in `tests/golden/ac_e1_3_hashes.txt`. §15.3.


#### Engine output stages (decimator, overdrive, tone, rotary, output)
- Decimator: one Kaiser-windowed quarter-band linear-phase FIR (100 dB stop band), N = 8D+1 so `latencySamples()` = D (35 at 44.1, 20 at 48 kHz). R-E1, §14.
- Overdrive: per-voice-sample monotone Newton on the reduced sinh equation, pure function of input and R_p, hard clip +-4.5 V, no extra oversampling; aliases -94 dB. R-E10, AC-E10.1, AC-E10.2.
- AC-E10.2 also runs at 44.1 kHz, because at 48 kHz every alias of a 1 kHz harmonic lands on a harmonic and is invisible. AC-E10.2, §13.
- Tone control: DF-I first-order bass then treble shelves, recomputed per voice sample during ramps; a settled, non-ramping 0 dB shelf is bypassed bit for bit. R-E10, AC-E10.3.
- Output stage: node = out x (v x e^2) with `LinearRamp` volume/expression; engine output = clamp(node x 0.5, -1, 1) in double, then float. R-E12.
- Engine B recursive states add `ctx.denorm` each update; the FIR decimator, overdrive and output stage are not recursive. R-E14.
- BBD: fractional delay line with 4-point Lagrange interpolation, d = 256/(f_c(1 + m x depth x tri)); one buffer, two taps per rotor, max 8.05 ms; delays within 0.002 ms. R-E11, AC-E11.2.
- Rotary filters: bilinear pre-warped at each section's f0/fc, DF-I in double; worst deviation wet_high 0.98 dB at 48 kHz (1.27 dB at 44.1, limit 1.5). R-E11, AC-E11.3.
- Rotor LFO: per host sample advance the `OnePole` rate, take tri from phi_n, then phi += v/f_s; RF, slow-rate trims, depth/AM and Mono/Stereo apply at the frame boundary. R-E11, R-E1.
- ROTARY ON: out = (1 - r) in + r rot, exactly `in` while settled off; Mono copies left to right while the right paths keep running. R-E11, AC-E11.5, AC-E11.6.
- Engine B tests: transfer functions from repeated white-noise FFT ratios; BBD delays as energy centroids minus analytic filter centroid; AM envelope from 2 kHz half-cycle peaks. §13.
- Engine B stages alone cost 2.2 % of real time natively (M4 Max, 48 kHz; overdrive 1.8 %) and 2.5 % under WASM. §9.1.


#### Panel model, MIDI, text, files, state
- `Command`/`Event` are 64-byte PODs (48-byte payload); `StateBlob` is a 64 KiB POD; `CoreState` holds bank, panel, slot, EDITED, 16 globals; all 46 values are `vtx3::Param`s in one table. §9.4, §4.
- Encodings: UpperChannel 0 = ALL; Zoom 0 = Fit, else 50..200 step 10; WindowScale per mille (0 = none, else 500..2000); trims as integer step multiples. §4.2, §4.4.
- Queues: command SPSC 1024, event SPSC 4096, pending-input 4096, MIDI staging 4096; full `post` returns false, staging drops MIDI, event overflow delivers `EventsLost`. §9.4, §14.
- Threading: atomic ownership token (render() only try-acquires); saved state published via seqlock; `loadState()` decodes into a latest-wins mailbox ordered by a global sequence number. §9.4, §14.
- Two API additions: `idle()` applies pending input when no audio renders (none for 500 ms); `postFromAudio()` takes host automation on the audio thread, stamped at next block start. §9.4, R-E1.
- Event timing: one pending list ordered by (position, arrival) for MIDI, commands, loads, audio and test commands, applied at the first frame boundary at/after position in fixed order. R-E1, R-E14.
- MIDI parser state persists across `midi()` calls; F8..FF ignored, SysEx skipped until F7/status, F1..F6 cancel running status and skip their data; orphan data ignored. R-M2.
- Note-offs (including velocity 0) bypass routing and release that channel's hold anywhere; other messages follow the Dual lower rule then upper; CCs/programs carry the routed manual. R-M1.
- Bank loads travel as staged commands `LoadBankBegin`, 64 x `LoadBankPart`, `LoadBankCommit`, applied atomically at Commit: one ordered channel, fixed-size commands. F-5, §14.
- Raw rename text travels as at most 48 bytes (always enough for the 12-character result); normalisation happens in the core. §4.3.
- The plugin's first-run KeyboardPlay off is set by a `ConfigurePlatform` command posted right after construction, effective only on the untouched first-run state. §4.4, AC-K2.2.
- UI bridge protocol: JSON UTF-8 strings over JUCE event `vtx3` (desktop) or the AudioWorklet port (web); raw intents in, values + display strings out; ordered snapshot. §9.4, R-P3, R-S3.
- CONFLICT: rotary button strings are `SLOW/FAST: SLOW` / `SLOW/FAST: FAST` (§5.2 rule over the R-P3 `SPEED` example); host `rot_fast` values stay `SLOW`/`FAST`. §2, §5.2, R-P3.
- Button strings `4': on|off`, `2 2/3': on|off`, `ROTARY ON: on|off`; selectors `<choice>: selected` / `<choice>: off`; `u_sel`/`l_sel` display the selected choice. R-P3, §12.
- R-P3 numbers exact in integers where rational; volume dB and percussion tau via `dmath::gainToDb`/`dmath::pow10`; tau shown in ms below 1000 ms, else s. R-P3, R-E14.
- Typed entry: optional sign and decimal (`7.9`, `.5`, `+10.`; no exponent/unit), exact decimal commit, >= 10^6 saturates; trims in shown unit; host text takes ON/OFF/choice names; settings untyped. R-U1, §5.5, §4.6.
- Name decoding is strict UTF-8 (RFC 3629); each byte of an invalid sequence is one `?`; lone-surrogate `\u` escapes decode to U+FFFD. §4.3.
- File-name notices drop the directory; names over 40 characters become the first 20, `…`, the last 19. §5.4.
- In-repo strict RFC 8259 JSON (`core/panel/json.{h,cpp}`): duplicate keys rejected everywhere, nesting max 64, whole file UTF-8, integers without `.`/`e`; file type from extension. §4.5, §14.
- Export reserved-name check compares the whole name with `CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9` (any case); `COM0` is not reserved. §4.5.
- State blob (`docs/STATE.md`): magic, u16 version, u32 prefix length 2827, fields, CRC32; later versions append; out-of-range values read as defaults/INIT. §4.7, R-D1.
- Default bank parsed once on first use from embedded `banks/vtx3-default.vtx3bank` (Instrument constructor); later calls never allocate; missing file gives an all-INIT bank. §15.3, R-E14.
- Default bank: 2 JAZZ, 3 GOSPEL, 4 ROCK, 5 BALLAD, 6 PERC, 7 FULL, 8 FLUTES, 9 REGGAE with lower accompaniment; sources `banks/default/NN-name.json`, other slots INIT. §15.3, §14.
- `SlotName` per changed slot carries the 30 fields so the bridge mirrors the bank; `RequestSnapshot.value` token echoed by `SnapshotBegin`/`SnapshotEnd`; unchanged STORE emits none. R-S1, §4.6.
- Slot selections report field changes with source `Slot` (host-visible); a `.vtx3` load always sets EDITED; bank load/row copy over the current slot leaves panel and EDITED. F-3, F-5, R-P2, R-S3.
- R-M1 CCs on any accepted channel share one table; only CC120/CC123 use the routed manual; CC64 and CC1 set EDITED; unaccepted-channel messages are ignored. R-M1, R-S2.
- Bridge `core/panel/bridge.cpp`: batched `flush()` per poll tick, exports wait for a snapshot round trip, web sends `download`, allocation-free `sendToUi`, texts cut at 2048 bytes. §5.3, §5.4, R-S3.
- Added `{"t":"file_read_error","name":…}` (UI to core): the core raises "Could not read ‹file name›" with §5.4 shortening; desktop calls `Bridge::fileReadError`. §5.4, R-P3.
- AC-S1.1 shared via `tests/panel/test_p_sync_hook.h`: core path in `test_p_sync.cpp`, real `AudioProcessor` host path in `tests/plugin/test_pl_sync.cpp`. §13.4, §13.3.
- `tests/run_wasm_tests.sh` writes `build-wasm/package.json` = `{"type":"commonjs"}` so Node loads the CommonJS test runner despite the root `"type": "module"`. §13.


#### UI / Toolchain, bundle, fonts
- Exact npm pins (lock committed): svelte 5.57.3 (only runtime dependency), vite 8.3.7 (8.3.8 was same-day), vitest 5.1.0, svelte-check 4.7.8, typescript 6.0.3 (svelte-check limit), @playwright/test 1.65.0; Node >= 22.12. §14, R-L2.
- One npm project at the repository root; Vite root `ui/`, output `ui/dist`; scripts `build`, `test`, `check` (`--fail-on-warnings`), `test:contrast`, `ui:harness`, `ui:screenshots`, plus web-slice scripts. §15.1, §15.2.
- Bundle: `base: './'`, `assetsInlineLimit: 0`, no preload polyfill, one JS and one CSS chunk; no raster files or `data:image/` in `ui/` (AC-SC3); COOP/COEP on strict port 5173. §9.4, §9.5, §15.2.
- Fonts: latin woff2 subsets of Barlow Condensed 500/600 and Oswald 500 copied unmodified from @fontsource 5.3.0 (OFL 1.1, `ui/src/fonts/OFL-*.txt`); fractions via U+2044, ◀ ▶ as SVG. §11, R-L2.
- Theme: `ui/src/theme.css` holds exactly the 16 §11 tokens (Vitest-checked); shading uses only gradients between tokens and translucent black/white. §11.


#### UI / Layout and look (§14 visual latitude)
- Geometry: 16 px wood cheeks, panel from y = 58 under the `--overlay` bar, knob rows y = 172/330, drawbar slot y = 96 with 30·p px travel, selectors y = 405, 8 × 4 px LEDs. §5.2, §11.
- Gap: an artwork-only `PERCUSSION` header was added to the Percussion box so its VOLUME knob is distinguishable from the master VOLUME. §5.2, KICKOFF.
- Scale: `transform: scale(s)` of the 1400 × 480 canvas; desktop s = clamp(fit, 0.5, 2), web also applies zoom and scrolls below 50 %; overlays share the transform (900 × 420 box at (250, 30)). §5.1, §4.4.
- Before the first snapshot only the empty panel artwork renders, so no value shows before the core has sent its state. R-S3.
- Tooltip: 350 ms hover delay, immediate while dragging, anchored above the control, `--legend` on `--tooltip`, text exactly as received from the core. R-P3, §14.


#### UI / Names, roles, Tab order (R-U3)
- Conflict: speed button printed legend and ARIA name are `SLOW/FAST` (§5.2 rule over the R-P3 example); percussion buttons `4′`/`2⅔′`; control names are §4.6 display names. §2, §5.2, R-P3, R-U3.
- Knobs/drawbars are `role="slider"`, toggles `aria-pressed` buttons, selectors `role="radio"` in named radiogroups; DOM order generated from `ui/src/tabOrder.ts`, no positive tabindex. R-U3, AC-U3.1.
- Every control and overlay element carries a stable `data-testid` (`ctl-<param>`, `bar-store`, `manager-row-9`, ...) for Playwright; nothing test-only in production code.
- Every button, select and checkbox carries explicit `tabindex="0"`, because macOS WebKit Tab otherwise reaches only text fields and skips buttons. R-U3.
- Overlays take focus (manager list first), cycle Tab/Shift+Tab in reading order with wrapping, restore focus on close; a click (not pointer-down) on the dimmer closes. R-U3, §5.4, §5.5.


#### UI / Pointer and keyboard details (R-U1, R-U1a, R-K2, R-U2)
- Drags compute `start + trunc(distance / px-per-unit)` from the last base point, re-basing when Ctrl/Cmd changes mid-drag; distances are CSS px ÷ scale. R-U1.
- Wheel: line/page event = one notch; pixel deltas give one notch per 100 CSS px (not scaled), reversal restarts; Shift+wheel counts; Ctrl+wheel is consumed without change. R-U1.
- The store is never written optimistically; fast relative changes stack on the last sent value (`ui/src/inflight.ts`), unrelated echoes win, unchanged values are not sent. R-S3, R-P2.
- Typed entry: double-click opens a field pre-filled with the core's text; Enter/blur sends raw text to the core, Esc reverts; Service fields likewise, Up/Down send ±1 step. R-U1, §5.5, R-P3.
- With Ctrl/Cmd/Alt held no map key acts; key-ups always release; notes above 96 held silently; shortcuts suspended in text fields; checkboxes toggle with Enter (Space is footswitch). R-K2, R-U2.
- Keyboard play off releases all held keys (via M/F9 or the store seeing the setting off); `pagehide` stands in for "the editor closes". R-K2, F-7.


#### UI / Manager, notices, files (§5.3, §5.4, F-5)
- Manager list is `role="grid"` (`aria-selected`, `aria-current`, `aria-activedescendant`); a 4 px move starts a pointer-capture row drag (not HTML5 drag and drop), with auto-scroll. §5.4.
- Rename sends raw text with no `maxlength` (a UTF-16 limit would cut wrongly); the core normalises; Enter/blur/close commits, Esc reverts and keeps the manager open.
- Notices and status shown verbatim from the core; one notice at a time (manager if open, else bar); status only when no notice, in §5.3 order; Settings shows "Could not save state".
- File drops: first file only, ignored before the web start gesture, manager opens; bytes go base64 as `import`, files over 1 MiB truncated to 1 MiB + 1 byte; web exports via `download`.
- Web MIDI device names over 40 characters are shortened in the middle (full name as ARIA name and tooltip); no inputs shows the heading only. §5.5, §8.


#### UI / Bridge (docs/ARCHITECTURE.md §12)
- `ui/src/bridge.ts` holds `Transport`, `JuceTransport`, `PortTransport` and `Bridge` (store written only from decoded messages); only `ui/src/protocol.ts` knows message shapes; pre-snapshot messages ignored. R-S3, §9.4.
- Web MIDI (`midi_inputs` in, `midi_enable` out) uses the same transport; the port the page hands the UI must reach both page and worklet (e.g. a forwarded MessageChannel).
- Web page seam: `ui/src/main.ts` mounts the desktop UI if `window.__JUCE__`, else runs §5.6 checks and imports `vtx3-web.js`, whose `loadEngine()` returns `{ port, services: { start() } }`.
- Bulk releases (blur, play off, text focus, page hide) send one `release_keys` when keys are held; single key-ups send `key … on:false` with the stored note.
- Unreadable files are reported with `{"t":"file_read_error","name":…}`; the core raises "Could not read ‹file name›", so the UI formats no notice. §5.4.
- `set` values are always sent as JSON integers (the bridge rounds defensively); `param.source` (now including `test`) is not used by the UI.
- Snapshot tokens stay in the core bridge: one token-free `snapshot` per `hello`, ordered with incremental messages; the UI applies every snapshot as the complete state.
- Speed button tooltip legend is the printed `SLOW/FAST` (`SLOW/FAST: SLOW` / `SLOW/FAST: FAST`), matching the panel legend and ARIA name.
- Type-in fields pre-fill with the core's `typed` text; Service fields show `display` (`0.70 Hz`) and switch to `typed` (`0.70`) while focused.


#### UI / Web start card and problem screens (§5.6)
- The start card covers the window and is dismissed by a click or key-down (swallowed with its key-up); Esc does not dismiss (no user activation); LEDs dark until then.
- Problem screens replace the UI with fixed texts for no cross-origin isolation (open http://localhost:5173, npm run web), no AudioWorklet, and engine/WASM load failure (run web/build.sh).


#### UI / Tests
- Vitest (`ui/test/*.test.ts`, Node) covers AC-K1.1, AC-K2.1, AC-U2.1, R-U1 laws incl. AC-U1.1, R-U3 Tab order, §5.1 scale, §5.2 geometry, store/bridge via fake core, AC-U3.1.
- `ui/scripts/contrast.mjs` computes WCAG 2 ratios from `theme.css`: `--legend` on `--overlay` 12.95:1, on `--tooltip` 15.76:1; runs via `npm run test:contrast` and Vitest.
- `ui/test/harness/` (own Vite config, port 5174) mounts the real UI against the fake core for screenshots (`npm run ui:screenshots <dir>`); not part of `ui/dist`.


#### Plugin and standalone / Build
- `plugin/CMakeLists.txt` carries the §9.3 `juce_add_plugin` block verbatim; macOS universal via `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` in CI; JUCE recommended flags but no LTO (R-E14 boundary). §9.2, §9.3.
- UI bundle built from a clean checkout (`npm ci`/`npm run build` on change, or `-DVTX3_UI_DIST_DIR`); `plugin/cmake/pack_ui.cmake` makes a deterministic zip embedded and served by the resource provider, no HTTP server. §9.4, R-L2.
- WebView2 SDK NuGet `Microsoft.Web.WebView2` 1.0.3485.44 (SHA-256 `bc09150b…`) downloaded at configure, statically linked loader, user data in `%TEMP%\VTX-3-WebView2`, background `--body`. R-L2, §9.2.
- pluginval v1.0.4 (not v2 betas) via `tools/run_pluginval.sh` with per-OS SHA-256, `--strictness-level 5 --validate-in-process`; VST3 from build artefacts, AU from `~/Library/Audio/Plug-Ins/Components`; GPL-3, never committed. AC-PL1.
- `vtx3_plugin_tests` is a `juce_add_console_app` with Catch2 v3.9.1 (ctest prefix `plugin: `); time simulated via `Processor::pump`; editor tests compiled out on Linux. §13, AC-S3.1.


#### Plugin and standalone / Host parameters, programs, state (§4.6, R-S1–R-S3)
- 32 host parameters from the core table (IDs = bridge keys, version hint 1; §4.6 Bool/Choice/Int; strings via `text::hostValue`); host text via `text::parseTyped`, then exact strings, else revert. §4.6, R-P3, R-U1.
- Host writes park in one atomic slot per parameter, forwarded via `postFromAudio(SetParam, Host)` or by timer `post()` after 200 ms without `processBlock`; writes equal to the agreed value dropped. §4.6, R-E1.
- Core-originated changes use `setValueNotifyingHost` on the message thread only when the value differs; a thread-local guard blocks feedback; Host-source changes never reported; gestures kept balanced. R-S3.
- `setStateInformation` decodes on the calling thread so parameters and program names follow at once; oversized blobs truncate and reset; `getStateInformation` calls `idle()` first. §4.7, R-D1, AC-PL3.
- Host programs: `setCurrentProgram` parks the index (enters as `SelectSlot` source Host); names follow `SlotName`/`CurrentSlot`; `updateHostDisplay` at most once per tick; `changeProgramName` ignored. §4.6, F-3, §4.3.
- Audio: no input, stereo or mono output; output below `FLT_MIN` flushed to 0 (no `ScopedNoDenormals`); tail 0 s; `setLatencySamples(latencySamples())` in constructor and `prepareToPlay`. §9.3, R-E1, R-E14.
- Build kind follows `wrapperType`; `ConfigurePlatform` posted in the constructor and applied first by `idle()`, so the plugin starts with keyboard play off. §4.4, AC-K2.2.


#### Plugin and standalone / Editor (§4.4, §5.1, §5.4, §5.6, R-K2, R-S3)
- Bridge connects on `hello` with a snapshot (build kind, pending notice); one batched `Bridge::flush()` per timer tick (<= 60 Hz); closing posts `ReleaseKeyboardKeys` and `uiDisconnected()`. R-S3, §5.3, F-7, R-K2.
- Zoom: open at saved `WindowScale` or zoom, else Fit on the primary display less 48 px; hand resizes within 700 × 240 … 2800 × 960 set `WindowScale` and Fit; no corner resizer, fixed aspect. §4.4, §5.1.
- §5.6 fallback when WebView2 fails or Linux `libgtk-3.so.0`/`libwebkit2gtk-4.1.so.0`/`-4.0.so.37` is missing: the editor shows the §5.6 sentence in a JUCE `Label`. §5.6.
- Native async `FileChooser`s from Documents: open `*.vtx3;*.vtx3bank` reading at most 1 MiB + 1 byte into `Bridge::importFile`; save via `File::replaceWithData`, failure "Could not write ‹full path›". §5.4, F-5.


#### Plugin and standalone / Standalone (§9.4, F-1, F-7, R-D2, §5.5)
- Own device holder (`AudioDeviceManager`, `AudioProcessorPlayer`, `PropertiesFile`) replaces `StandalonePluginHolder`; `VTX-3.settings` keeps `audioSetup` and `knownMidiInputs`; new inputs enabled; `filterState` removed. §4.4, §9.4.
- When an enabled MIDI input disappears or is switched off, `ReleaseMidiKeys` is posted; the list is watched with `MidiDeviceListConnection`. R-M1.
- Settings "Audio/MIDI devices…" opens JUCE's `AudioDeviceSelectorComponent` in a non-modal window; status "No audio output available." while no active output. §5.5, §5.3, §10.
- Window is a `DocumentWindow` with native title bar, minimise and close, the editor as only content (`BorderedComponentBoundsConstrainer`); close quits the app. §9.4, §5.1.
- F-1: `state.bin` (max 64 KiB + 1 byte) loads before audio starts; unreadable or invalid files become `state.bad` with "State was reset."; zero-length means first run, no notice. F-1, §4.7, §5.3.
- F-7 save: 1 s after the last `StateChanged`, at most 5 s while changing; write `state.bin.tmp-<pid>` then rename; OS error text; quit applies queued commands, then saves. F-7, AC-F7.1.
- Test builds (`VTX3_STANDALONE_TEST_BUILD`) honour `VTX3_STATE_DIR` and `VTX3_LAUNCH_CHECK_MS=N` (prints status to stdout and quits, needing no OS permission); release builds ignore both. R-D2.


#### Web build / Toolchain and build
- Pins: emsdk/emcc 6.0.13 (`web/build.sh` refuses other versions), Playwright 1.65.0 with Chromium 1254 and WebKit 2388, axe-core 4.14.0 (MPL-2.0, test only); Node >= 22.12. §14, R-L2.
- `web/build.sh` configures `-DVTX3_BUILD_WEB=ON` in `build-wasm-web/`, builds `vtx3_web` and writes `vtx3-core.js`/`.wasm` plus unbundled `vtx3-web*.js` page modules to gitignored `ui/public/`. §15.2.
- Flags: `-O3 -msimd128 -sWASM_WORKERS` plus R-E14 flags (also on `vtx3_core` in the web tree); link `-sAUDIO_WORKLET`, `-sEXPORT_NAME=createVtx3Core`, fixed 64MB memory; no relaxed SIMD, no resampler. §15.2, R-E14, R-E1.


#### Web build / Threads, bridge, transport
- The core lives on the page's main thread (Instrument, `vtx3::Bridge` with `Platform::Web`, 60 Hz idle/poll); the audio thread only calls `midi()` and `render()` per 128-frame quantum. §9.4, §14, R-E14.
- Transport: the UI gets one end of a page-owned `MessageChannel`, not the node's port; the page answers `midi_enable`, sends `midi_inputs`, forwards the rest; per-tick output single or `batch`. §14, R-S3.
- Before the first gesture the AudioContext stays suspended (re-suspended if it self-starts) and the core runs via `idle()`; the gesture calls `resume()` and requests Web MIDI. §5.6, F-1.
- Sample rate: `new AudioContext({latencyHint: 'interactive'})` at the default rate, recreated at 48 kHz if outside 44.1–192 kHz; without any context the core runs at 48 kHz. R-E1.
- "Context fails to start" = no context/worklet/node, `resume()` rejected, or not running 3 s after the gesture; "No audio output available." shows until it runs. §5.6, §5.3.


#### Web build / Web MIDI
- Timing: frame = round(currentTime × rate) + 128 − round(age × rate / 1000), never backwards, queued in a 4096-entry shared SPSC ring of <= 7-byte pieces for `Instrument::midi()`. R-E1, R-M2.
- Inputs requested once after the gesture (`sysex: false`); only unchecked IDs stored (`devices`); a vanished or (gap) unchecked input releases MIDI-held keys via a ring marker and `postFromAudio()`. §4.4, §5.5, R-M1.


#### Web build / Persistence (R-D3, F-7)
- IndexedDB `vtx3` version 1, store `state`: `current` = the §4.7 blob as `Uint8Array`, `devices` = strings; 5 s open timeout; non-binary or oversized `current` resets with "State was reset.".
- Save 1 s after the last change, at most 5 s; at once on hidden `visibilitychange`/`pagehide` with `IDBTransaction.commit()`; gap: `beforeunload` also saves (WebKit); e2e tests reload, not tab close. F-7, AC-F7.1.
- Without IndexedDB "Changes will not be saved in this browser." shows, no retry; failing writes raise "Could not save state: ‹browser error text›" once, status until a success. F-7, §5.3, §8.


#### Web build / Serving, test build, checks
- `npm run web` = `node web/serve.mjs` (Vite, strict port 5173, COOP `same-origin` + COEP `require-corp`), clear exits for taken port or missing WASM; `npm run preview` serves `ui/dist`. §15.2.
- Test build `npm run web -- --test` swaps in `web/test/vtx3-web.js` (Web MIDI double, AnalyserNode tap) via `window.__vtx3TestConfig`; `web/check-dist.mjs` keeps test files and raster images out. §10, AC-SC3.
- e2e (`npm run test:e2e`): Chromium and WebKit, viewport 1400 × 560, 4 workers, expectations in `tests/e2e/helpers.ts` written from SPEC.md; "silence" is < −100 dBFS. §13, §10.
- AC-SC1 baselines: Chromium only, per project/OS in `tests/e2e/__screenshots__/<project>-<os>/` (<= 0.1 % pixels, 50/100/200 %); Linux set from `tests/e2e/linux-docker.sh --update-sc1`, committed. AC-SC1.


#### Web build / Linux run in Docker (macOS)
- `tests/e2e/linux-docker.sh` runs the e2e suite on Linux from a Mac in digest-pinned `mcr.microsoft.com/playwright:v1.65.0-noble` as `linux/amd64`, tree copied in, CI `web` job commands. §13, AC-SC1.
- WebKit on Linux self-starts a new AudioContext ~120 ms after construction (AC-SC2 failed); the page now watches from construction and suspends it before the gesture; an e2e test forces it. §5.6, F-1, AC-SC2.
- Browsers adjust download names (WebKit/Linux spaces to `_`, Chromium a leading space); AC-F5.1 checks the proposed name exactly and the browser's suggestion against it. §4.5, §5.4, AC-F5.1.
- The F-7 "at least every 5 s" test changes the value in one direction only, because alternating Up/Down could save an identical blob and miss it. F-7.


#### CI, licences, benchmarks / Workflows (§15.1, owner CI rule)
- Triggers: `.github/workflows/ci.yml` on `pull_request` into `main` (opened, reopened, synchronize) and `workflow_dispatch`; `smoke.yml` on push to `main`; cancel-in-progress, read-only permissions, job timeouts. §15.1.
- ci.yml jobs: `licences`, `ui`, `desktop` matrix (AC-B1 README commands, ctest with goldens, pluginval, signing), `wasm` (Node 22), `web` (e2e dev and preview, `check:dist`), `bench` (AC-N1.1). §13, §15.1.
- Runners: `macos-15` universal, deployment target 13.0, core suite also under Rosetta; `windows-2022` MSVC x64 via `ilammy/msvc-dev-cmd` (Git `/usr/bin/link` removed); `ubuntu-24.04` with `xvfb-run -a`. §9.2, AC-PL1.
- Ubuntu packages per JUCE 9.0.5 `docs/Linux Dependencies.md` (ALSA, freetype, fontconfig, X11, `libwebkit2gtk-4.1-dev`, `libgtk-3-dev`, build tools, xvfb); curl, JACK, LADSPA, OpenGL omitted. §9.2, §15.1.
- Pins: actions by commit SHA (checkout v7.0.1, setup-node v7.1.0, setup-python v7.1.0, cache v6.1.0, upload-artifact v7.0.2, msvc-dev-cmd v1.13.0); Node 22.23.4; Python 3.12; emsdk 6.0.13 via `.github/actions/emsdk`. §13, §14.
- Caches: `~/.npm`, `~/emsdk` per version, `~/.cache/ms-playwright`, ccache for macOS/Linux desktop via `CMAKE_<LANG>_COMPILER_LAUNCHER`; JUCE submodule and Windows compile not cached. §15.1.
- Signing: macOS `codesign` (hardened runtime) with optional notarise and staple, Windows `signtool` SHA-256 + RFC 3161 timestamp; steps skip without secrets; signed artefacts kept 14 days. §15.1.
- AU in CI: `AudioComponentRegistrar` is restarted before pluginval so the freshly installed component is registered. AC-PL1.
- AC-SC1 in CI compares against the committed Chromium-on-Linux baselines and never runs `--update-snapshots`; a missing baseline fails. AC-SC1.
- Smoke (phase 2) on ubuntu-24.04: builds `vtx3_tests`, runs `"AC-E1.3*,AC-E4.1*" --warn UnmatchedTestSpec`, `tools/check_licences.py titles` and `tools/check_branding.py`. Owner rule.
- Benchmark command is `tools/bench/run_bench.sh` (S8), with its output also copied into the job summary. AC-N1.1.


#### CI, licences, benchmarks / Licence check (R-L3, AC-L1.1)
- A title is the words general, public, then licence or license, in any case, separated by whitespace or comment characters, with or without GNU (Affero = AGPL); not after Lesser/Library; SPDX ids and abbreviations are not titles. R-L3.
- Scope: every git index entry except gitlinks, `docs/`, `SPEC.md` and `KICKOFF.md`, read from the working tree; untracked files skipped; binaries scanned as UTF-8 with replacement. R-L3.
- AC-L1.1 test `tests/compliance/test_compliance.py` checks a clean copy passes, a title planted in `core/organ/constants.h` fails, plus variants, non-matches, exclusions and untracked files. AC-L1.1.
- The three AC-L classes are ctest tests named by AC ID in `tests/CMakeLists.txt` (native only, `find_package(Python3 3.10 REQUIRED)`), also run directly and in CI. §13.


#### CI, licences, benchmarks / LICENSES.md and the licence rule (R-L1, R-L2, R-L4, AC-L4.1)
- `tools/check_licences.py components` derives the shipped list: 13 JUCE modules via `JUCE.spdx.json`, their compiled contained packages, WebView2 pin, Emscripten runtime, npm production packages, `@font-face` families. R-L4, AC-L4.1.
- Each shipped item needs a `## … Shipped components` row with name, version and licence; JUCE code must say "Starter" (JUCE 9 Starter EULA, never AGPL); a missing `docs/LICENSES.md` fails. R-L1, R-L4.
- R-L2 applies to every `package-lock.json` package: production permissive list (MIT ... OFL-1.1), build/test also MPL-2.0 (`lightningcss` 1.33.0, `axe-core` 4.14.0), all listed; nothing shipped GPL-family. R-L1, R-L2.
- Exempt from the allowed-licence rule: JUCE's vendored libraries (JUCE row, LICENSES.md §1.1) and executed-only tools Git, GCC, npm CLI and Python (LICENSES.md §3). R-L2.
- OS-loaded platform libraries (libwebkit2gtk-4.1, GTK 3, ALSA, FreeType under FTL, fontconfig, X11, libstdc++/libgcc under the Runtime Library Exception) are not shipped; LICENSES.md §2 lists them. R-L1.
- Of the 19 npm production packages only `svelte` and `clsx` reach `ui/dist` (measured from a source-mapped build); all 19 are listed. R-L4.


#### CI, licences, benchmarks / Branding check (R-L5, AC-L5.1)
- `tools/check_branding.py` matches the five R-L5 words case-insensitively in `ui/src/`, `plugin/` and, with `--build-dir`, the built metadata of `*_artefacts`; an empty build dir errors; AC-L5.1 plants words. R-L5, AC-L5.1.


#### CI, licences, benchmarks / README (§15.1)
- The README documents per-OS prerequisites, submodules, core and plugin builds (`build-plugin/`), WASM tests, `web/build.sh`, `npm run web`, all checks, benchmarks, R-D2 state locations and install folders.
- The manual WASM command list gained `printf '{"type":"commonjs"}' > build-wasm/package.json`, as `tests/run_wasm_tests.sh` does, so Node accepts the CommonJS test runner.
- `docs/STATE.md` exists (Panel slice); `docs/LICENSES.md` is new.
- The README entries above cite Spec §15.1.
- Benchmark `tools/bench/bench.cpp` (`vtx3_bench`, `VTX3_BUILD_BENCH`) via `tools/bench/run_bench.sh [native|wasm]`: median of 5 heavy Dual runs, fails at native >= 15 % / WASM >= 50 %; measured 3.86 % / 4.17 %. §9.1, AC-N1.1.


#### Final verification (S14)
- `tools/linux-docker-check.sh` runs the README Ubuntu commands in digest-pinned `ubuntu:24.04` as `linux/amd64` with Node 22.23.4; steps `core`, `core-clang`, `plugin` (ctest, pluginval under `xvfb-run -a`); no benchmark. AC-B1, AC-PL1.
- Linux link fix: `core/CMakeLists.txt` sets `POSITION_INDEPENDENT_CODE ON` on `vtx3_core` and `vtx3_core_test` for native builds (PIE core broke `VTX-3.so`); goldens and hashes unchanged. §9.2, AC-B1, AC-PL1.
- The README Ubuntu package list gains `curl` and `unzip` for `tools/run_pluginval.sh`; the GitHub runner images have both, so `ci.yml` is unchanged. §15.1.
- Web-only files (`vtx3-core.*`, `vtx3-web*.js`, `*.wasm`, `*.wasm.map`) are excluded from the desktop bundle by a regex passed to `pack_ui.cmake`; the AC-SC3 plugin test checks this. §9.4, §15.2.
- Two harmless GCC 13 warnings remain: `-Wtype-limits` in `core/organ/probe.cpp` and `-Wredundant-decls` for `createPluginFilter` in `plugin/src/StandaloneApp.cpp`; clang reports neither.


#### Spec conflicts
- Rotary speed button: the §5.2 rule beats the R-P3 example, so it prints and is named `SLOW/FAST`, core strings `SLOW/FAST: SLOW` / `SLOW/FAST: FAST`, host `rot_fast` values `SLOW`/`FAST`. §2, §5.2, R-P3.


#### Retuned (D) constants
- `CLICK_AMP_V` (`kClickAmpV`, `core/organ/constants.h`) 0.15 V -> 0.271 V, the smallest 0.001 V change meeting AC-E9.1 0.60 V +- 0.02 V (0.580046 V); supersedes S8's 0.282 V; hashes re-pinned. R-E9.

## 8. Known gaps and what a person needs to do

- **Branches and CI:**
  - All work is on the local branch `develop/vcx3`. `main` is unborn: under the owner's git rule nothing is committed
    to it.
  - Merging to `main`, or opening the pull request into `main`, is the owner's call. That pull request is what runs
    the full CI matrix (`ci.yml`): macOS, Windows, Ubuntu, WASM, web and benchmarks. The merge then runs `smoke.yml`.
  - No remote exists, so CI has never run.
- **Installed plug-ins:** the plugin build installs them (`COPY_PLUGIN_AFTER_BUILD`, SPEC §9.3). On this Mac,
  `~/Library/Audio/Plug-Ins/VST3/VTX-3.vst3` and `~/Library/Audio/Plug-Ins/Components/VTX-3.component` are now
  installed; delete them if they are not wanted.
- **JUCE licence (R-L1):** VTX-3 uses JUCE 9 under the Starter EULA. That applies only while the licensee's revenue or
  funding over the previous 12 months is at most $20,000. Above that, a paid JUCE licence is needed. Nothing GPL or
  AGPL is linked or shipped; pluginval is downloaded only to validate.
- **§15.4 human follow-ups.** Each is a (D) value, or a check only a person can do:

| Item | Constant(s) / scope | How to close it |
| --- | --- | --- |
| Which top-octave bus has F8′ | `harp_table.h` (2′) | board inspection |
| Top-octave divisors and duty | the N set, `TOS_DUTY` 0.50 | divider data sheet |
| Bus summing law, edge phase | linear, falling-edge | tone-LSI data sheet, or scope a bus with 1–3 keys |
| Scan clock | the 2.6 ms frame | scope it |
| Signal level | A_S 0.25 V, 0.5 per volt | measure the output of one 8′ key |
| Drawbar law | 3 dB per step | nine level readings |
| Percussion | decay law, 6:1 ratio, linear VCA | scope the envelope |
| Key click | uniform noise, no retrigger, gate edges, `CLICK_AMP_V` (now 0.271 V; the one-shot computes to 6.5 ms against the printed 4 ms) | record bursts for single keys and fast repeats |
| Overdrive | topology, diode parameters, ±4.5 V (small-signal gain −1.8, not −2) | re-read the stage; sine sweep at three knob positions |
| Tone control | ±12 dB, 250 Hz, 3 kHz | derive from the tone-stack values, or sweep |
| Rotary | f_c, m, slow rates, AM depth and phase, mix gains, the 800 Hz high-pass, the high-path pre-filter, the 1.0 s high-rotor time constant | sweeps and impulses into RETURN; frequency-count the BBD clocks |
| Dual mode | shared oscillator, percussion on the upper manual only | two-manual service manual |
| Panel | artwork, cap colours, control positions | owner's manual photos |
| Real devices and browsers | — | play the standalone and plugin with a real MIDI keyboard on each OS, in a DAW per format; the web build in Chrome, Edge and Safari |
| Distribution | — | signed and notarised installers, public hosting, a name and trade-dress check before any release |

- **Minor notes:**
  - GCC 13 reports two harmless warnings in first-party code (`-Wtype-limits` in `core/organ/probe.cpp`,
    `-Wredundant-decls` in `plugin/src/StandaloneApp.cpp`).
  - `docs/ARCHITECTURE.md` §1–§2 still describe how the parallel slices were assigned during the build.
