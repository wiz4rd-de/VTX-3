# VCX3

A virtual divide-down organ: one C++17 core (`vcx3_core`), a JUCE plugin and standalone app, and a locally
hosted web build, sharing one Svelte UI. `SPEC.md` is the product spec; `docs/ARCHITECTURE.md` describes the
code.

## Requirements

- CMake ≥ 3.25 and Ninja
- A C++17 compiler (Apple clang / clang / GCC / MSVC)
- For the WASM build: emsdk **6.0.13** (`./emsdk install 6.0.13 && ./emsdk activate 6.0.13`)
- Network access at configure time only (Catch2 v3.9.1 is fetched by CMake)
- Plugin builds (later): `git submodule update --init --depth 1` for JUCE 9.0.5

## Native build and tests

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_TESTS=ON
cmake --build build -j14
ctest --test-dir build -j14 --output-on-failure
```

`ctest` runs every Catch2 test case of `build/tests/vcx3_tests` plus the determinism lint (R-E14). The test
binary can also be run directly, e.g. `build/tests/vcx3_tests "[engine]"` or `build/tests/vcx3_tests "AC-E2.1*"`.

## WASM tests (same test binary under Node)

```sh
tests/run_wasm_tests.sh             # emcmake build in build-wasm/, runs every non-[native] test, sharded
tests/run_wasm_tests.sh "[engine]"  # a Catch2 test spec
```

The script sources `~/emsdk/emsdk_env.sh` (override with `EMSDK=...`), uses emsdk's Node (or `NODE=...`) and
runs `JOBS` shards in parallel (default: all CPUs). Manual equivalent:

```sh
source ~/emsdk/emsdk_env.sh
emcmake cmake -S . -B build-wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_TESTS=ON
cmake --build build-wasm -j14 --target vcx3_tests
node build-wasm/tests/vcx3_tests.js "~[native]"
```

## Benchmark (§9.1)

```sh
tools/bench/run_bench.sh            # native (build/) and WASM under Node (build-wasm-bench/, -O3 -msimd128)
tools/bench/run_bench.sh native     # or: cmake --build build --target vcx3_bench && build/tools/bench/vcx3_bench
tools/bench/run_bench.sh wasm
```

Dual, 20 keys per manual, all drawbars 8, percussion on, OD 127, rotary on, Stereo, 48 kHz, 10 s; prints the
median of 5 runs as % of real time and µs per 128-sample block and exits non-zero at native ≥ 15 % or
WASM ≥ 50 %.

## CMake options

| Option | Default | Meaning |
| --- | --- | --- |
| `VCX3_BUILD_TESTS` | ON | Catch2 test binary `vcx3_tests` (links `vcx3_core_test`, the core with the test interface) |
| `VCX3_BUILD_BENCH` | = `VCX3_BUILD_TESTS` | Render benchmark `vcx3_bench` (`tools/bench`, links the release core) |
| `VCX3_BUILD_PLUGIN` | OFF | JUCE plugin and standalone (adds `third_party/JUCE` and `plugin/`) |
| `VCX3_BUILD_WEB` | OFF | Web AudioWorklet module (Emscripten only; `web/`) |
