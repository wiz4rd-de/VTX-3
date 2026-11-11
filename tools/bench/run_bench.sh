#!/usr/bin/env bash
# Builds and runs the §9.1 render benchmark (AC-N1.1): natively and as WASM under Node.
#
#   tools/bench/run_bench.sh            # both; exit status 1 if either is over its limit
#   tools/bench/run_bench.sh native     # native only (build dir: build/, or NATIVE_BUILD_DIR)
#   tools/bench/run_bench.sh wasm       # WASM only (build dir: build-wasm-bench/, or WASM_BUILD_DIR)
#   EMSDK=/path/to/emsdk NODE=/path/to/node tools/bench/run_bench.sh wasm
#
# Load: Dual, 20 keys held per manual, all drawbars 8, percussion on, OD 127, rotary on, Stereo, 48 kHz,
# 10 s, median of 5 runs. Each run prints % of real time and microseconds per 128-sample block. Limits:
# native < 15 %, WASM < 50 % of real time (§9.1). The WASM build uses the web build's -O3 -msimd128.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WHAT="${1:-all}"
NATIVE_BUILD="${NATIVE_BUILD_DIR:-$ROOT/build}"
WASM_BUILD="${WASM_BUILD_DIR:-$ROOT/build-wasm-bench}"
EMSDK="${EMSDK:-$HOME/emsdk}"
if command -v nproc >/dev/null 2>&1; then CPUS="$(nproc)"; else CPUS="$(sysctl -n hw.ncpu)"; fi

configure() {   # configure <build dir> <cmake args...>: Ninja on a fresh build dir, else keep its generator
  local dir="$1"
  shift
  if [ -f "$dir/CMakeCache.txt" ]; then
    "$@" -B "$dir" -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_BENCH=ON >/dev/null
  else
    "$@" -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_BENCH=ON >/dev/null
  fi
}

status=0

if [ "$WHAT" = "all" ] || [ "$WHAT" = "native" ]; then
  configure "$NATIVE_BUILD" cmake -S "$ROOT"
  cmake --build "$NATIVE_BUILD" --target vcx3_bench -j "$CPUS" >/dev/null
  echo "== native =="
  "$NATIVE_BUILD/tools/bench/vcx3_bench" || status=1
fi

if [ "$WHAT" = "all" ] || [ "$WHAT" = "wasm" ]; then
  if ! command -v emcc >/dev/null 2>&1; then
    if [ -f "$EMSDK/emsdk_env.sh" ]; then
      # shellcheck disable=SC1091
      source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
    else
      echo "emcc not found: install emsdk 6.0.13 or set EMSDK" >&2
      exit 1
    fi
  fi
  NODE="${NODE:-${EMSDK_NODE:-node}}"
  configure "$WASM_BUILD" emcmake cmake -S "$ROOT" -DVCX3_BUILD_TESTS=OFF -DCMAKE_CXX_FLAGS=-msimd128
  cmake --build "$WASM_BUILD" --target vcx3_bench -j "$CPUS" >/dev/null
  # The emitted runner is CommonJS; the repository's package.json declares "type": "module".
  printf '{"type":"commonjs"}\n' >"$WASM_BUILD/package.json"
  echo "== wasm ($("$NODE" --version)) =="
  "$NODE" "$WASM_BUILD/tools/bench/vcx3_bench.js" || status=1
fi

exit "$status"
