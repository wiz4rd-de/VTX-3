# VTX-3 licences

VTX-3 itself is © 2026 Marco Funk, a personal project, not licensed for redistribution (`"license": "UNLICENSED"`
in `package.json`). This file lists every third-party component that ships inside a VTX-3 build, with its
licence (SPEC R-L2, R-L4), then, separately, the build and test tools, which never ship.

`tools/check_licences.py components` (ctest `AC-L4.1 …`, and CI) checks this file against machine-readable
sources: the JUCE modules the plugin links (`plugin/CMakeLists.txt`, closed over the module dependencies in
`JUCE.spdx.json` of the JUCE checkout in `.cache/deps`) with the third-party code they contain, the WebView2 SDK pin, the Emscripten
pin of `web/build.sh`, the npm production dependencies (`npm ls --omit=dev --all`), the fonts of
`ui/src/fonts/fonts.css`, and the whole npm tree of `package-lock.json` (every platform). A row matches by its
first cell (the name), its version and its licence. The same script applies R-L2's licence rule to every npm
package.

Nothing under the GPL or AGPL is linked or shipped (R-L1). JUCE is offered under the AGPL-3.0 or its commercial
licences; VTX-3 uses it under the **JUCE 9 Starter EULA** (revenue or funding of the licensee at most $20,000 over
the previous 12 months).

## 1. Shipped components

### 1.1 JUCE 9.0.7 (plugin and standalone; fetched by the build at the version AudioPluginsCore pins, unmodified)

The modules the plugin links. All are JUCE's own code under the JUCE 9 Starter EULA.

| Component | Version | Licence | Notes |
| --- | --- | --- | --- |
| `juce_audio_basics` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_audio_devices` | 9.0.7 | JUCE 9 Starter EULA | standalone audio and MIDI devices |
| `juce_audio_formats` | 9.0.7 | JUCE 9 Starter EULA | dependency of `juce_audio_utils` |
| `juce_audio_plugin_client` | 9.0.7 | JUCE 9 Starter EULA | VST3 / AU / Standalone wrappers |
| `juce_audio_processors` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_audio_processors_headless` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_audio_utils` | 9.0.7 | JUCE 9 Starter EULA | device selector of the standalone |
| `juce_core` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_data_structures` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_events` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_graphics` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_gui_basics` | 9.0.7 | JUCE 9 Starter EULA | |
| `juce_gui_extra` | 9.0.7 | JUCE 9 Starter EULA | `WebBrowserComponent` |
| `@juce-framework/webview` | 1.0.0 | JUCE 9 Starter EULA | JUCE's own interop script, compiled into `juce_gui_extra` and injected into the editor's page; the UI does not import the npm package |

Third-party code inside those modules, as JUCE 9.0.7's `JUCE.spdx.json` lists it (SPDX identifiers). JUCE
compiles it into the module; listed for every OS even where a platform API replaces it.

| Component | Version | Licence | Notes |
| --- | --- | --- | --- |
| VST3 SDK | 3.8.0 | MIT | `juce_audio_processors_headless`; the VST3 format |
| pslextensions | — | LicenseRef-Public-Domain | PreSonus VST3 extension headers, `juce_audio_processors_headless` |
| AudioUnitSDK | 1.1.0 | Apache-2.0 | `juce_audio_plugin_client`; the AU format (macOS) |
| LunaSVG | 3.5.0 | MIT | `juce_graphics` (SVG) |
| PlutoVG | 1.3.2 | MIT | `juce_graphics` (used by LunaSVG) |
| HarfBuzz | 15.0.0 | MIT-Modern-Variant | `juce_graphics` (text shaping) |
| SheenBidi | 2.9.0 | Apache-2.0 | `juce_graphics` (bidirectional text) |
| libpng | 1.6.58 | libpng-2.0 | `juce_graphics` |
| jpeglib | 10.0 | IJG | `juce_graphics` |
| libwebp | 1.6.0 | BSD-3-Clause | `juce_graphics` |
| zlib | 1.3.2 | Zlib | `juce_core` |
| FLAC | 1.5.0 | BSD-3-Clause | `juce_audio_formats` |
| libogg | 1.3.6 | BSD-3-Clause | `juce_audio_formats` |
| libvorbis | 1.3.7 | BSD-3-Clause | `juce_audio_formats` |
| Opus | 1.6.1 | BSD-3-Clause | `juce_audio_formats` |
| opusfile | 0.12-59-g6dfd29e | BSD-3-Clause | `juce_audio_formats` |
| libopusenc | 0.3 | BSD-3-Clause | `juce_audio_formats` |

Contained in the linked modules but **not compiled** in this configuration, so not shipped (the check verifies
each condition against `plugin/CMakeLists.txt`): the ASIO SDK (Steinberg ASIO licence or GPL-3.0; `JUCE_ASIO`
stays 0), the AAX SDK (Avid or GPL-3.0; AAX is not in `FORMATS`), Oboe (Android only), and LV2, lilv, serd, sord
and sratom (no LV2 format, LV2 hosting off). JUCE modules the plugin does not link (`juce_animation`,
`juce_javascript`, `juce_opengl`, `juce_dsp`, `juce_box2d`, …) and their third-party code do not ship either.

### 1.2 Windows only

| Component | Version | Licence | Notes |
| --- | --- | --- | --- |
| Microsoft.Web.WebView2 | 1.0.3485.44 | BSD-3-Clause | the WebView2 SDK's licence (BSD-style, `LICENSE.txt` of the NuGet package); fetched by the build (SHA-256 pinned), loader linked statically |

### 1.3 Web build only

| Component | Version | Licence | Notes |
| --- | --- | --- | --- |
| Emscripten runtime | 6.0.13 | MIT or University of Illinois/NCSA | the JS glue, Wasm worker / audio worklet support and system libraries emcc links into `vtx3-core.js` / `vtx3-core.wasm`: musl libc (MIT), libc++ / libc++abi and compiler-rt (Apache-2.0 WITH LLVM-exception) |

### 1.4 UI bundle (every build: embedded in the plugin and standalone, served by the web build)

npm production dependencies (`npm ls --omit=dev --all`). Only `svelte` and `clsx` end up in `ui/dist` (measured
from the bundle's source map); the others are Svelte's compiler dependencies, installed as production
dependencies of `svelte` but used only at build time.

| Component | Version | Licence | In `ui/dist` |
| --- | --- | --- | --- |
| `svelte` | 5.57.3 | MIT | yes (runtime) |
| `clsx` | 2.1.1 | MIT | yes (used by the Svelte runtime) |
| `@jridgewell/gen-mapping` | 0.3.13 | MIT | no |
| `@jridgewell/remapping` | 2.3.5 | MIT | no |
| `@jridgewell/resolve-uri` | 3.1.2 | MIT | no |
| `@jridgewell/sourcemap-codec` | 1.6.0 | MIT | no |
| `@jridgewell/trace-mapping` | 0.3.31 | MIT | no |
| `@sveltejs/acorn-typescript` | 1.0.13 | MIT | no |
| `@types/estree` | 1.0.10 | MIT | no |
| `acorn` | 8.19.0 | MIT | no |
| `aria-query` | 5.3.1 | Apache-2.0 | no |
| `axobject-query` | 4.1.0 | Apache-2.0 | no |
| `devalue` | 5.9.4 | MIT | no |
| `esm-env` | 1.2.2 | MIT | no |
| `esrap` | 2.4.0 | MIT | no |
| `is-reference` | 3.0.3 | MIT | no |
| `locate-character` | 3.0.0 | MIT | no |
| `magic-string` | 0.30.21 | MIT | no |
| `zimmerframe` | 1.1.5 | MIT | no |

Fonts, bundled as woff2 (`ui/src/fonts/`, licence texts `OFL-*.txt` alongside):

| Component | Version | Licence | Notes |
| --- | --- | --- | --- |
| Barlow Condensed | @fontsource/barlow-condensed 5.3.0, latin 500 and 600 | OFL-1.1 | © 2017 The Barlow Project Authors |
| Oswald | @fontsource/oswald 5.3.0, latin 500 | OFL-1.1 | © 2016 The Oswald Project Authors |

## 2. Platform libraries (not shipped)

Provided by the operating system or the browser and loaded at run time; VTX-3 does not ship them.

| Platform | Libraries |
| --- | --- |
| macOS | system frameworks (Cocoa, WebKit, CoreAudio, CoreMIDI, AudioToolbox, …) and libc++ |
| Windows | the Microsoft Edge WebView2 Runtime and the Microsoft Visual C++ runtime |
| Linux | libwebkit2gtk-4.1 and GTK 3 (LGPL-2.1-or-later, loaded at run time), ALSA `libasound` (LGPL-2.1-or-later), FreeType (used under the FreeType Licence, FTL), fontconfig (MIT-style), X11 libraries (MIT), libstdc++ / libgcc (GPL-3.0 with the GCC Runtime Library Exception, which exempts compiled programs) |
| Web | the browser (Web Audio, Web MIDI, IndexedDB) |

## 3. Build and test tools (not shipped)

Used to build or test VTX-3; nothing of them is linked into or shipped with a build. Tools that are only run (not
linked, not in the repository) may have any licence; pluginval is GPL-3.0 and is downloaded separately.

| Tool | Version | Licence | Notes |
| --- | --- | --- | --- |
| CMake | ≥ 3.25 | BSD-3-Clause | |
| Ninja | any | Apache-2.0 | |
| Apple clang (Xcode), MSVC (Visual Studio 2022), GCC | — | the vendors' licences | compilers; GCC is GPL-3.0, its runtime exception covers the output |
| AudioPluginsCore | v2.0.0 | MIT | Marco Funk's shared CMake modules and test harness; fetched by CMake, its harness is compiled into `VTX3Tests` only |
| Catch2 | 3.16.1 | BSL-1.0 | fetched by CMake (`FetchContent`), linked into the test binaries only |
| emsdk / Emscripten | 6.0.13 | MIT or University of Illinois/NCSA | toolchain of the WASM tests, the web build and the WASM benchmark |
| Node.js | ≥ 22.12 (CI: 22.23.4) | MIT | runs the UI tool chain, the WASM tests and benchmark; bundles npm (Artistic-2.0) |
| Python | ≥ 3.10 | PSF-2.0 | `tools/*.py` (standard library only) |
| Git | any | GPL-2.0 | version control, fetching sources; run, never linked |
| pluginval | v1.0.4 | GPL-3.0 | downloaded by `tools/run_pluginval.sh` into `.cache/pluginval/` (SHA-256 pinned); never committed, vendored or linked |
| Microsoft.Web.WebView2 (SDK headers) | 1.0.3485.44 | BSD-3-Clause | build input on Windows; its static loader ships (section 1.2) |
| Playwright browsers | Chromium 158.0.8127.18 (r1254), WebKit r2388 | Chromium: BSD-3-Clause and others; WebKit: LGPL-2.1 and BSD-2-Clause | downloaded by `npx playwright install` for the e2e tests |
| Xvfb (`xvfb-run`) | Ubuntu 24.04 package | MIT/X11 | virtual display for the Linux plugin tests and pluginval |
| GitHub Actions: `actions/checkout`, `actions/setup-node`, `actions/setup-python`, `actions/cache`, `actions/upload-artifact`, `ilammy/msvc-dev-cmd` | pinned in `.github/workflows/` | MIT | CI only |

npm build and test packages: the complete development tree of `package-lock.json`, every platform's optional
packages included (`tools/check_licences.py npm-table` prints these rows). R-L2 allows MPL-2.0 here, for build and
test tools only: `lightningcss` (Vite's CSS tool) and `axe-core` (the accessibility checks of the e2e tests).

| Package | Version | Licence | Notes |
| --- | --- | --- | --- |
| `@emnapi/core` | 2.0.0-beta.2 | MIT | optional, platform-specific |
| `@emnapi/runtime` | 2.0.0-beta.2 | MIT | optional, platform-specific |
| `@emnapi/wasi-threads` | 2.2.0 | MIT | optional, platform-specific |
| `@napi-rs/wasm-runtime` | 1.2.6 | MIT | optional, platform-specific |
| `@oxc-project/types` | 0.156.0 | MIT |  |
| `@playwright/test` | 1.65.0 | Apache-2.0 |  |
| `@rolldown/binding-android-arm-eabi` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-android-arm64` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-darwin-arm64` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-darwin-x64` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-freebsd-x64` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-arm-gnueabihf` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-arm64-gnu` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-arm64-musl` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-ppc64-gnu` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-s390x-gnu` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-x64-gnu` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-linux-x64-musl` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-openharmony-arm64` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-wasm32-wasi` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-win32-arm64-msvc` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/binding-win32-x64-msvc` | 1.2.19 | MIT | optional, platform-specific |
| `@rolldown/pluginutils` | 1.1.0 | MIT |  |
| `@sveltejs/load-config` | 0.2.3 | MIT |  |
| `@sveltejs/vite-plugin-svelte` | 7.3.1 | MIT |  |
| `@tsconfig/svelte` | 5.0.8 | MIT |  |
| `@tybys/wasm-util` | 0.10.4 | MIT | optional, platform-specific |
| `@types/chai` | 5.2.3 | MIT |  |
| `@types/deep-eql` | 4.0.2 | MIT |  |
| `@types/node` | 22.20.5 | MIT |  |
| `@vitest/mocker` | 5.1.0 | MIT |  |
| `@vitest/spy` | 5.1.0 | MIT |  |
| `assertion-error` | 2.0.1 | MIT |  |
| `axe-core` | 4.14.0 | MPL-2.0 |  |
| `chai` | 6.3.0 | MIT |  |
| `chokidar` | 4.0.3 | MIT |  |
| `deepmerge` | 4.3.1 | MIT |  |
| `detect-libc` | 2.1.2 | Apache-2.0 |  |
| `es-module-lexer` | 2.3.2 | MIT |  |
| `estree-walker` | 3.0.3 | MIT |  |
| `expect-type` | 1.4.0 | Apache-2.0 |  |
| `fdir` | 6.5.0 | MIT |  |
| `fsevents` | 2.3.3 | MIT | optional, platform-specific |
| `lightningcss` | 1.33.0 | MPL-2.0 |  |
| `lightningcss-android-arm64` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-darwin-arm64` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-darwin-x64` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-freebsd-x64` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-linux-arm-gnueabihf` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-linux-arm64-gnu` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-linux-arm64-musl` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-linux-x64-gnu` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-linux-x64-musl` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-win32-arm64-msvc` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `lightningcss-win32-x64-msvc` | 1.33.0 | MPL-2.0 | optional, platform-specific |
| `magic-string` | 1.4.5 | MIT |  |
| `mri` | 1.2.0 | MIT |  |
| `nanoid` | 3.3.20 | MIT |  |
| `obug` | 2.2.1 | MIT |  |
| `obug` | 3.0.0 | MIT |  |
| `picocolors` | 1.1.1 | ISC |  |
| `picomatch` | 4.0.7 | MIT |  |
| `playwright` | 1.65.0 | Apache-2.0 |  |
| `playwright-core` | 1.65.0 | Apache-2.0 |  |
| `postcss` | 8.5.32 | MIT |  |
| `readdirp` | 4.1.2 | MIT |  |
| `rolldown` | 1.2.19 | MIT |  |
| `sade` | 1.8.1 | MIT |  |
| `source-map-js` | 1.2.2 | BSD-3-Clause |  |
| `std-env` | 4.3.0 | MIT |  |
| `svelte-check` | 4.7.8 | MIT |  |
| `tinybench` | 6.2.3 | MIT |  |
| `tinyexec` | 1.3.1 | MIT |  |
| `tinyglobby` | 0.2.17 | MIT |  |
| `tslib` | 2.9.1 | 0BSD | optional, platform-specific |
| `typescript` | 6.0.3 | Apache-2.0 |  |
| `undici-types` | 6.21.0 | MIT |  |
| `vite` | 8.3.7 | MIT |  |
| `vitefu` | 1.1.3 | MIT |  |
| `vitest` | 5.1.0 | MIT |  |
| `why-is-node-running` | 3.2.1 | MIT |  |
