# VTX-3 build plan

Vertical slices in dependency order. Each slice ends with all tests green (native + WASM for core), a commit, and its
DECISIONS.md entries. IDs refer to SPEC.md. Work happens on branch `develop/vcx3`.

## S0 Foundation (repo, build, test harness)
**Status: done** — merged on `develop/vcx3`.
- Root `CMakeLists.txt` (CMake ≥ 3.25; options `VTX3_BUILD_PLUGIN`, `VTX3_BUILD_WEB`, `VTX3_BUILD_TESTS`), `vtx3_core`
  static library (C++17, no JUCE), determinism flags (R-E14: `-ffp-contract=off`, `/fp:precise`, no fast-math).
- JUCE 9.0.5 as submodule `third_party/JUCE`; Catch2 v3.9.1 pinned; emsdk 6.0.13 pinned.
- Own math library (`sin`, `cos`, `tan`, `exp`, `log`, `pow`, `sinh`, `tanh`) — R-E14.
- Public API of §9.4 (`Instrument`, `Command`, `Event`, `StateBlob`), the test-only interface of §9.4, the frame scheduler of
  R-E1 and the event queues.
- Native test runner and the same Catch2 binary under emcc/Node.
- `docs/ARCHITECTURE.md`: module map, commands/events, UI bridge protocol, test interface.

## S1 Tone generator, key scan, MIDI notes — R-E1 (frames), R-E2, R-E3, R-M1 (notes), R-M2
**Status: done** — merged on `develop/vcx3`.
AC-E2.1, AC-E2.2, AC-E2.3, AC-E2.4, AC-E3.1, AC-E3.2, AC-E3.3, AC-M2.1, AC-E1.2 (notes only).

## S2 Harp, buses, fixed filters, summers, mixer, presets, Dual — R-E4, R-E5, R-E6, R-E7, R-E13
**Status: done** — merged on `develop/vcx3`.
AC-E4.1 (61 × 9 golden table in test data), AC-E4.2, AC-E4.3, AC-E5.1, AC-E5.2, AC-E6.1, AC-E7.1, AC-E7.2, AC-E7.3,
AC-E7.4, AC-E13.1.

## S3 Percussion and key click — R-E8, R-E9
**Status: done** — merged on `develop/vcx3`.
AC-E8.1, AC-E8.2, AC-E8.3, AC-E8.4, AC-E9.1 (gate length + spectrum; level once S4 exists), AC-E9.2, AC-E9.3.

## S4 Decimator, overdrive, tone control, volume/output — R-E1 (decimator, smoothing, latency), R-E10, R-E12
**Status: done** — merged on `develop/vcx3`.
AC-E1.1, AC-E1.4, AC-E10.1, AC-E10.2, AC-E10.3, AC-E12.1.

## S5 Rotary effect — R-E11
**Status: done** — merged on `develop/vcx3`.
AC-E11.1, AC-E11.2, AC-E11.3, AC-E11.4, AC-E11.5, AC-E11.6.

## S6 Panel model, CCs, programs, text — R-M1 (CC/program/routing), R-P1–R-P4, R-S1, R-S2, F-2, F-3, F-4, F-6, F-8, §4.3
**Status: done** — merged on `develop/vcx3`.
AC-M1.1–AC-M1.7, AC-P2.1 (core), AC-P3.1 (core strings), AC-P4.1, AC-S1.1 (command/bridge/CC), AC-S2.1, AC-F3.1 (core),
AC-F4.1 (core), AC-F6.1 (core), AC-F8.1 (core).

## S7 Files, state, default bank, bridge codec — §4.5, §4.7, R-D1–R-D5, §15.3
**Status: done** — merged on `develop/vcx3`.
AC-D1.1, AC-D1.2, AC-D4.1, AC-D5.1, AC-D5.2, AC-D6.1. `docs/STATE.md`, `tools/make_default_bank.py`,
`banks/vtx3-default.vtx3bank` embedded in the core.

## S8 Determinism, real-time safety, click calibration, goldens — R-E9 (calibration), R-E14
**Status: done** — merged on `develop/vcx3`.
AC-E9.1 (level, `CLICK_AMP_V` retune), AC-E14.1, AC-E14.2, AC-E14.3, AC-E1.2 (full stream), AC-E1.3 (goldens, committed
last), WASM parity of the whole core suite.

## S9 UI — §5, §11, R-P1, R-P3 (display only), R-K1, R-K2, R-U1–R-U3
**Status: done** — merged on `develop/vcx3`.
Svelte 5 + TypeScript bundle in `ui/` shared by all builds; `ui/src/keyboard.ts`; `ui/src/bridge.ts`; Vitest.
AC-K1.1, AC-K2.1 (Vitest); UI parts of AC-U1.1, AC-U2.1, AC-U3.1 (contrast script).

## S10 Plugin and standalone — §4.4 (zoom), §4.6, §9.3, §9.4, F-1, F-7, R-D2, R-S3
**Status: done** — merged on `develop/vcx3`.
JUCE `AudioProcessor`, `WebBrowserComponent` editor with the embedded bundle, custom standalone app, `state.bin`.
AC-PL1 (pluginval strictness 5), AC-PL2, AC-PL3, AC-S1.1 (host), AC-S3.1, AC-F1.1 (standalone), AC-F7.1 (standalone),
AC-K2.2.

## S11 Web build — §5.6, §15.2, R-E1 (web), R-D3, F-1, F-7
**Status: done** — merged on `develop/vcx3`.
`web/worklet.cpp`, `web/build.sh` → `ui/public/`, `npm run web` (Vite, port 5173 strict, COOP/COEP), IndexedDB,
Web MIDI, test doubles of §10. AC-B2, AC-SC2, AC-SC3, AC-S3.3, AC-F1.1 (web), AC-F7.1 (web).

## S12 End-to-end flows — Playwright (Chromium + WebKit) against the web build
**Status: done** — merged on `develop/vcx3`.
AC-P1.1, AC-P2.1, AC-P3.1 (tooltips), AC-F3.1, AC-F4.1, AC-F5.1, AC-F6.1, AC-F8.1, AC-S3.2, AC-U1.1, AC-U2.1, AC-U3.1
(Tab order, axe-core), AC-SC1 (baselines committed last).

## S13 CI, licences, branding, benchmarks, docs — §9.1, §15.1, R-L1–R-L5
**Status: done** — merged on `develop/vcx3`.
`.github/workflows/` (PR-into-main full matrix + manual dispatch; post-merge smoke only — owner CI rule),
`tools/check_licences.*`, `tools/bench`, README, `docs/LICENSES.md`. AC-L1.1, AC-L4.1/L5.1, AC-N1.1, AC-B1.

## S14 Final verification and report
**Status: done** — S14a (web/UI: Playwright on macOS and in a Linux container, AC-SC1 Linux baselines, §6 walkthrough), S14b (native macOS, Linux in Docker, housekeeping), REPORT.md.
Full suite + benchmarks; scripted Playwright walkthrough of every §6 flow in Single and Dual with inspected screenshots;
standalone launch check (window, audio to default/null device, `state.bin`, clean quit); REPORT.md.

## Ownership (subagents, coordinated from the main session)
| Phase | Slices | Runs |
| --- | --- | --- |
| 1 | S0, S1 | alone (defines interfaces) |
| 2 | S2+S3 · S4+S5 · S6+S7 · S9 | in parallel, separate worktrees, merged by the orchestrator |
| 3 | S8 · S10 · S11+S12 | in parallel |
| 4 | S13, S14 | orchestrator + one agent |
