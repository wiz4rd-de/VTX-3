Build the application specified in SPEC.md. Work fully autonomously from start to finish. Do not ask questions or wait for confirmation at any point.

## Setup
- The project documents `VTX3-SPEC.md` and `VTX3-KICKOFF.md` go into the repository root as `SPEC.md` and `KICKOFF.md`, unchanged. Every reference to SPEC.md and KICKOFF.md means these files.
- If the working directory is not a git repository, initialise one. Commit locally. Push only if a remote is already configured; never create remotes, repositories or accounts.
- Network access is needed only at build time: cloning JUCE, installing npm packages, emsdk, Catch2, the WebView2 SDK (Windows) and pluginval. Pin every version and record it in DECISIONS.md. VTX-3 itself never uses the network at runtime.
- Do not search for, download or use any service manual, schematic, owner's manual or other material about the original instrument. Every value you need is in SPEC.md.

## Source of truth
- SPEC.md defines the product. Build exactly what it specifies, with no extra features, screens, settings or controls.
- Section 14 (Implementer's Latitude) lists what is yours to decide. Section 9.4 lists binding technical constraints. Everything else is decided.
- The engine formulas, component values and tables in §7.1 (above all the harp table of R-E4, the filter table of R-E5 and the resistor tables of R-E6), the host parameter table in §4.6 and the file formats in §4.5 are exact. Treat them as data, not as suggestions.
- Every engine constant in §7 is tagged R, S, C or D. Put every D constant in `core/organ/constants.h` as one named value with its tag in a comment, and the R-E4 / R-E6 tables in `core/organ/harp_table.h`.
- Model the organ structurally (one clock, dividers, key → tone → bus lookup, 45 fixed filters, resistor sums). Do not replace it with additive sine synthesis, and do not add tonewheel-organ behaviour the spec does not list.

## When something is unclear
If the spec does not cover a situation, choose the simplest behaviour consistent with the spec's overview (§1), glossary (§2) and existing rules — the one that adds no new state, setting or UI. Record the choice in DECISIONS.md (what, why, which spec section it relates to) and continue. Never stop to ask.

If two parts of the spec contradict each other, the more specific one wins: an acceptance criterion over a rule, and a rule over an illustrative example in prose (such as `12 GOSPEL`). The tables of §4.5, §4.6, §5.2 and §7 are rules, not examples. One exception, from the SPEC.md preface: R, S and C values and the §7 formulas are never changed to make a test pass. If an acceptance criterion cannot pass with them, retune the D constant involved by the smallest change that passes (R-E9 names the one retune that is expected: `CLICK_AMP_V`). Record every conflict and every retuned constant (old value, new value, reason) in DECISIONS.md.

## External services
There are none (§10). VTX-3 makes no network requests and needs no credentials. Tests use the Web MIDI and audio test doubles that §10 describes, and the test-build capture and injection points of §9.4. Never block on missing hardware, browsers, devices, operating systems, CI runners or signing secrets. Anything that needs them is listed in §15.4 or below and is not part of your acceptance.

## Operating systems you are not running on
You build and test on the operating system you are running on, plus the WASM build. Criteria that need macOS, Windows or Linux when you are not on it (AU, pluginval per OS, the cross-OS goldens of AC-E1.3, the benchmarks on `ubuntu-24.04`) are covered by the CI workflow you write (§15.1). If CI can run (a remote with GitHub Actions is configured and pushing is possible), run it and fix failures. If it cannot, keep the workflow complete and correct, make every criterion pass on your own OS and under WASM, and list each criterion verified only by the workflow as "not run" in REPORT.md. This is not a reason to stop.

## How to work
1. Read SPEC.md fully. Write PLAN.md: a task list ordered into vertical slices, each mapped to the R-/F-/AC- IDs it satisfies. The recommended order in §14 is a good default.
2. Set up the repository so it builds, runs and tests from a clean checkout on macOS, Windows, Ubuntu and with emcc. Set up CI (§15.1).
3. Implement slice by slice. After each slice, run all tests, fix failures, and commit.
4. Implement every acceptance criterion in §13 as an automated test, with the AC ID in the test name. Engine criteria run natively and under WASM with identical expectations, except where §13 says native only. "Analytic response" tests compute their reference from the §7 component values inside the test, never from engine code. User-facing flows get end-to-end tests that drive the real UI (Playwright, Chromium and WebKit, against the web build, which uses the same UI bundle as the desktop builds). Commit golden files (AC-E1.3 hashes, AC-E4.1, AC-SC1) only once the criteria they depend on pass.
5. When all slices are done:
   1. Run the full suite and the benchmarks (§9.1).
   2. Run `npm run web` and exercise every flow in §6 through the front panel, the registration manager, Settings and Service, in both Single and Dual mode, by scripted Playwright sessions whose screenshots you inspect.
   3. Start the standalone app on your OS (under xvfb on Linux) and check that it opens its window, renders audio to the default or a null device, writes `state.bin` and quits cleanly.
   4. Fix anything broken.

## Definition of done
- Every AC in SPEC.md §13 has a passing automated test, natively and under WASM where §13 says so, on your OS; the rest are in the CI workflow (see above).
- The plugin passes pluginval at strictness 5 (AC-PL1) on your OS.
- The licence check passes, and docs/LICENSES.md and docs/STATE.md exist.
- Everything builds and runs from a clean checkout with the commands documented in README.md.
- No TODOs, placeholder screens or stubbed features remain, except the test doubles defined in §10 and the test-build interface of §9.4.

## Final report
When done, write REPORT.md:
- what was built;
- how to run it;
- test results (count and pass rate per suite and per OS actually run, benchmark numbers), and every criterion not run with the reason;
- every D constant you retuned;
- every entry in DECISIONS.md;
- known gaps, including anything from §15.4 a human now needs to check.
