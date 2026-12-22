# VTX-3

A virtual divide-down organ: one C++17 core (`vtx3_core`), a JUCE plugin (VST3, AU on macOS) and standalone app,
and a locally hosted web build, sharing one Svelte UI. `SPEC.md` is the product spec; `docs/ARCHITECTURE.md`
describes the code, `docs/STATE.md` the saved state, `docs/LICENSES.md` the licences, `DECISIONS.md` every choice
the spec left open.

Every command below runs from the repository root. Network access is needed at build time only
(AudioPluginsCore, JUCE, Catch2, npm packages, the WebView2 SDK on Windows, emsdk, pluginval, Playwright's browsers); VTX-3
itself never uses the network.

## Requirements

All platforms:

- CMake ≥ 3.25 and Ninja
- A C++17 compiler: Apple clang (Xcode), MSVC (Visual Studio 2022) or GCC / clang on Linux
- Git
- Python ≥ 3.10 (standard library only): the licence and branding checks of the test suite, `tools/*.py`
- Node.js ≥ 22.12 with npm: the UI bundle. Plugin builds run `npm ci` and `npm run build` themselves.

| OS | Install |
| --- | --- |
| macOS (builds run on macOS 13+) | Xcode (the full app, for the AU and `auval`), then `brew install cmake ninja node python` |
| Windows 10 22H2+ / 11 x64 | Visual Studio 2022 with "Desktop development with C++" (MSVC x64; it includes CMake and Ninja), Node.js ≥ 22.12, Python ≥ 3.10, Git for Windows (Git Bash runs the `.sh` scripts). The Microsoft Edge WebView2 Runtime (part of Windows 11) runs the editor. |
| Ubuntu 24.04 | the packages below, plus Node.js ≥ 22.12 from nodejs.org (Ubuntu's own `nodejs` is too old) |

```sh
sudo apt-get install build-essential pkg-config cmake ninja-build git python3 \
  libasound2-dev libfreetype-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev \
  libgtk-3-dev libwebkit2gtk-4.1-dev xvfb xauth curl unzip
```

(`curl` and `unzip` fetch and unpack pluginval in `tools/run_pluginval.sh`.)

WASM tests and the web build (macOS and Linux): emsdk **6.0.13** in `~/emsdk` (or set `EMSDK` to its directory):

```sh
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
~/emsdk/emsdk install 6.0.13 && ~/emsdk/emsdk activate 6.0.13
```

## Sources

```sh
git clone <repository-url> vtx3 && cd vtx3
tools/fetch_core.sh --juce                 # AudioPluginsCore and JUCE in .cache/deps
```

[AudioPluginsCore](https://github.com/wiz4rd-de/AudioPluginsCore) pins JUCE, Catch2 and pluginval;
`cmake/Versions.cmake` pins its release (v2.0.0: JUCE 9.0.7, Catch2 v3.16.1, pluginval v1.0.4). CMake fetches what
a build needs into `.cache/deps/` itself. The script is only needed for the test AC-L4.1 in a build without the
plugin (it reads JUCE's SPDX file). To update, change the release tag there and the JUCE version in
`docs/LICENSES.md`.

## CMake options

| Option | Default | Meaning |
| --- | --- | --- |
| `VTX3_BUILD_TESTS` | ON | Catch2 test binary `vtx3_tests` (links `vtx3_core_test`, the core with the test interface), the licence and branding tests, and with the plugin `vtx3_plugin_tests`, the aliasing tests `VTX3Tests` and a pluginval test |
| `VTX3_BUILD_BENCH` | = `VTX3_BUILD_TESTS` | render benchmark `vtx3_bench` (`tools/bench`, links the release core) |
| `VTX3_BUILD_PLUGIN` | OFF | JUCE plugin and standalone (adds AudioPluginsCore with JUCE, and `plugin/`) |
| `VTX3_BUILD_WEB` | OFF | Web AudioWorklet module (Emscripten only; `web/`, configured by `web/build.sh`) |
| `VTX3_UI_DIST_DIR` | empty | an already built `ui/dist` for the plugin build, so it runs no npm |
| `TEMPLATE_ALIASING_THRESHOLD_DB` | -90 | AudioPluginsCore's aliasing limit for AC-E1.5, in dB relative to the fundamental |
| `TEMPLATE_PLUGINVAL_STRICTNESS` | 10 | strictness of the pluginval test in `ctest` (`TEMPLATE_ENABLE_PLUGINVAL=OFF` leaves it out) |
| `VTX3_STANDALONE_TEST_BUILD` | `VTX3_BUILD_TESTS` | the standalone honours `VTX3_STATE_DIR` and `VTX3_LAUNCH_CHECK_MS` |

## Core library and tests

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_TESTS=ON
cmake --build build -j8
ctest --test-dir build -j8 --output-on-failure
```

`ctest` runs every Catch2 test case of `build/tests/vtx3_tests`, the determinism lint (R-E14) and the AC-L1.1,
AC-L4.1 and AC-L5.1 checks. The test binary can also be run directly, e.g. `build/tests/vtx3_tests "[engine]"` or
`build/tests/vtx3_tests "AC-E2.1*"`.

## Plugin and standalone

```sh
cmake -S . -B build-plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_PLUGIN=ON -DVTX3_BUILD_TESTS=ON
cmake --build build-plugin -j8
ctest --test-dir build-plugin -j8 --output-on-failure          # Linux: xvfb-run -a ctest --test-dir build-plugin ...
tools/run_pluginval.sh build-plugin                            # Linux: xvfb-run -a tools/run_pluginval.sh build-plugin
```

- The build produces the VST3, the standalone app and, on macOS, the AU in
  `build-plugin/plugin/VTX3_artefacts/Release/` (`VST3/VTX-3.vst3`, `Standalone/VTX-3.app` / `VTX-3.exe` / `VTX-3`,
  `AU/VTX-3.component`). It runs `npm ci` and `npm run build` for the embedded UI bundle; `-DVTX3_UI_DIST_DIR=<dir>`
  uses a built bundle instead.
- **The build installs the plug-ins** (`COPY_PLUGIN_AFTER_BUILD`, SPEC §9.3) into the user plug-in folders, where
  hosts find them: `~/Library/Audio/Plug-Ins/VST3` and `~/Library/Audio/Plug-Ins/Components` (macOS),
  `%CommonProgramFiles%\VST3` (Windows: the build needs an elevated prompt), `~/.vst3` (Linux).
- `ctest` here runs the core suite, the plugin tests (prefix `plugin: `, with the real `AudioProcessor`) and the AC-L
  checks, AC-L5.1 including this build's plugin metadata (Info.plist, `moduleinfo.json`, …).
- The aliasing tests (AC-E1.5, prefix `VTX3Tests: `) play single notes through the plugin and fail when more than
  -90 dB of the output, relative to the fundamental, is not a harmonic of the note. Alone:
  `ctest --test-dir build-plugin -R aliasing`.
- `tools/run_pluginval.sh` (AC-PL1) downloads pluginval v1.0.4 (GPL-3.0, a separate tool: never committed or
  linked) into `.cache/pluginval/`, checks its SHA-256 and validates at strictness 5: the VST3, and on macOS the
  installed AU. On Windows run it from Git Bash.
- macOS release binaries, as CI builds them: add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0` to the configure command (universal, macOS 13+).
- Windows: run the commands in an elevated "x64 Native Tools Command Prompt for VS 2022" (Ninja needs the MSVC
  environment). With the Visual Studio generator instead use `-G "Visual Studio 17 2022" -A x64`, then
  `cmake --build build-plugin --config Release` and `ctest --test-dir build-plugin -C Release`.
  The WebView2 SDK is downloaded by the configure step.

Start the standalone with `open build-plugin/plugin/VTX3_artefacts/Release/Standalone/VTX-3.app` (macOS),
`build-plugin\plugin\VTX3_artefacts\Release\Standalone\VTX-3.exe` (Windows) or
`build-plugin/plugin/VTX3_artefacts/Release/Standalone/VTX-3` (Linux).

### Linux: build in Docker

On Linux the plugins can also be built with nothing but Docker installed (no Node.js, compiler or `-dev` packages):

```sh
tools/docker-build.sh                 # builds, then installs the VST3 into ~/.vst3
tools/docker-build.sh --no-install    # only builds
```

The VST3 and the standalone are in `build-docker/plugin/VTX3_artefacts/Release/` (`VST3/VTX-3.vst3`,
`Standalone/VTX-3`). The script mounts the repository into an Ubuntu 24.04 container (`docker/Dockerfile`, built on
the first run) and runs as your user, so the files belong to you and later runs only rebuild what changed. It is a
release build without tests; see "Linux tests in Docker" for those.

To run them, the system needs glibc 2.38 and the libstdc++ of GCC 13.2 or newer (Ubuntu 24.04, Debian 13; not
Ubuntu 22.04 or Debian 12, where only a native build runs), and WebKitGTK for the panel: `libwebkit2gtk-4.1-0`
(Debian, Ubuntu), `webkit2gtk4.1` (Fedora) or `webkit2gtk-4.1` (Arch). The script ends with a warning when something
is missing.

## WASM tests (the core test binary under Node)

```sh
tests/run_wasm_tests.sh             # emcmake build in build-wasm/, runs every non-[native] test, sharded
tests/run_wasm_tests.sh "[engine]"  # a Catch2 test spec
```

The script sources `~/emsdk/emsdk_env.sh` (override with `EMSDK=...`), uses emsdk's Node (or `NODE=...`; CI uses
Node 22) and runs `JOBS` shards in parallel (default: all CPUs). Manual equivalent:

```sh
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_TESTS=ON
cmake --build build-wasm -j8 --target vtx3_tests
printf '{"type":"commonjs"}\n' > build-wasm/package.json
node build-wasm/tests/vtx3_tests.js "~[native]"
```

## Web build (macOS, Linux)

```sh
npm ci
web/build.sh       # emcc 6.0.13 (it refuses any other version): vtx3_core + web/worklet.cpp -> ui/public/
npm run web        # http://localhost:5173, with COOP/COEP; exits if the port is taken
```

`npm run web` stops with a message naming `web/build.sh` when `ui/public/` has no WASM build.
`npm run build` then `npm run preview` serves the production bundle `ui/dist` on the same port.

## UI checks and tests

```sh
npm ci
npm run check            # svelte-check
npm test                 # Vitest (AC-K1.1, AC-K2.1, UI logic)
npm run test:contrast    # AC-U3.1 contrast pairs of ui/src/theme.css
npm run build            # ui/dist
npm run check:dist       # AC-SC3: no raster images and no test-build code in ui/dist
npm run check:web        # type check of web/
```

## End-to-end tests (Playwright, Chromium and WebKit)

```sh
npx playwright install chromium webkit      # Linux: npx playwright install --with-deps chromium webkit
web/build.sh
npm run test:e2e                            # npm run build, then the suite against npm run web
VTX3_E2E_PREVIEW=1 npx playwright test -c tests/e2e/playwright.config.ts   # against the production bundle
```

The AC-SC1 screenshot baselines live per browser and OS in `tests/e2e/__screenshots__/<project>-<os>/`
(`chromium-linux`, `chromium-darwin`); SPEC §13.4 names Chromium on Linux. Results go to `test-results/`.
CI compares only the Linux set. On a Mac, regenerate `chromium-darwin` after a change of the panel with:

```sh
npm run build && npx playwright test -c tests/e2e/playwright.config.ts --project chromium -g AC-SC1 --update-snapshots
```

### The Linux run on macOS (Docker)

SPEC §13 runs the UI criteria in Chromium and WebKit on Linux. On a Mac, `tests/e2e/linux-docker.sh` runs them
in Playwright's own image for the pinned version (`mcr.microsoft.com/playwright:v1.65.0-noble`, pinned by digest,
as `linux/amd64` like CI's runners; Docker Desktop emulates it on Apple silicon):

```sh
web/build.sh                                 # on the host: the WASM build is platform-independent
tests/e2e/linux-docker.sh                    # dev server and production bundle, Chromium and WebKit, check:dist
tests/e2e/linux-docker.sh --update-sc1       # regenerate the chromium-linux AC-SC1 baselines that changed
tests/e2e/linux-docker.sh -- -g AC-F5.1      # extra arguments go to every `playwright test` run
```

The script copies the working tree (tracked and untracked files that are not ignored, plus the WASM build in
`ui/public/`; no `node_modules`, whose native binaries belong to the host) into a fresh container, runs `npm ci`
there and copies the Playwright results to `test-results/linux-docker/` (`VTX3_DOCKER_OUT`) and, with
`--update-sc1`, the baselines to `tests/e2e/__screenshots__/chromium-linux/`. Network access is needed for the
image pull and `npm ci` only. `VTX3_E2E_WORKERS` sets the Playwright workers.

## Linux tests in Docker (from any host)

```sh
tools/linux-docker-check.sh                 # core build + full core ctest with GCC (the AC-E1.3 goldens on Linux)
tools/linux-docker-check.sh core-clang      # the same with clang
tools/linux-docker-check.sh plugin          # plugin build, plugin ctest and pluginval (VST3) under xvfb-run
tools/linux-docker-check.sh all             # core, core-clang, plugin
```

The way to check the Ubuntu criteria (AC-B1, the cross-OS AC-E1.3 hashes, AC-PL1 for the Linux VST3) on
another OS before CI. The script runs the Ubuntu commands above in an `ubuntu:24.04` container (pinned by
digest; `linux/amd64`, as the GitHub runners, which Docker Desktop on Apple silicon runs with Rosetta) with the
README's packages, clang and Node.js 22, on a copy of the working tree without its ignored files (no host build
directories). It needs Docker and network access (packages, AudioPluginsCore, Catch2,
JUCE, npm, pluginval); `JOBS` sets the parallelism (default 8, capped by the
container's memory) and the log goes to `build-linux-docker/`. Under emulation a full `all` run takes much longer
than natively, and its benchmark numbers would mean nothing, so it runs no benchmark.

## Licence and branding checks

```sh
python3 tools/check_licences.py                          # R-L3 licence titles, R-L4 docs/LICENSES.md, R-L2 npm licences
python3 tools/check_branding.py --build-dir build-plugin # R-L5 in ui/src, plugin/ and the built plugin metadata
python3 tests/compliance/test_compliance.py -v           # AC-L1.1, AC-L4.1, AC-L5.1 (also run by ctest)
```

On Windows use `python` for `python3`. `tools/check_licences.py npm-table` prints the `docs/LICENSES.md` rows of
the npm packages after a dependency change.

## Benchmarks (§9.1, AC-N1.1)

```sh
tools/bench/run_bench.sh            # native (build/) and WASM under Node (build-wasm-bench/, -O3 -msimd128)
tools/bench/run_bench.sh native     # or: cmake --build build --target vtx3_bench && build/tools/bench/vtx3_bench
tools/bench/run_bench.sh wasm
```

Dual mode, 20 keys per manual, everything on, 48 kHz, 10 s, median of 5 runs, natively and compiled with emcc under
Node; it prints the render time as a share of real time and in µs per 128-sample block. The limits (native 15 %,
WASM 50 %) apply to a GitHub `ubuntu-24.04` runner; the script exits non-zero above them.

## Where state lives

- **Standalone** (R-D2): `state.bin` (and `state.bad` after a reset) in `~/Library/Application Support/VTX-3/`
  (macOS), `%APPDATA%\VTX-3\` (Windows) or `~/.config/VTX-3/` (Linux). JUCE's audio and MIDI device settings are in
  `VTX-3.settings` next to that folder (`~/Library/Application Support`, `%APPDATA%`, `~/.config`). Test builds
  use the directory in `VTX3_STATE_DIR` instead, for both files.
- **Plugin:** in the host's project (`getStateInformation`).
- **Web** (R-D3): the browser's IndexedDB database `vtx3` for `http://localhost:5173`.
- The blob format is `docs/STATE.md`.

## Continuous integration

`.github/workflows/ci.yml` runs the full suite on pull requests into `main` (and on a manual dispatch): the
licence and branding checks; the UI checks; macOS (universal), Windows (MSVC x64) and Ubuntu 24.04 desktop builds
from a clean checkout with the commands above, their ctest suites, the x86_64 slice under Rosetta and pluginval;
the WASM test suite and the web build with the Playwright suite on Ubuntu; and the benchmarks. Signing and
notarisation run only when their secrets exist. `.github/workflows/smoke.yml` runs a short smoke test after a
merge to `main`. No workflow runs for other branches: check changes locally with the commands above.
