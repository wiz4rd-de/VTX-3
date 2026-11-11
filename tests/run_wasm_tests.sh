#!/usr/bin/env bash
# Builds the core test binary with emcc (pinned emsdk 6.0.13) and runs it under Node with the same
# expectations as the native build; tests tagged [native] are excluded (SPEC §13).
#
#   tests/run_wasm_tests.sh                 # build + run all non-native tests, sharded over all CPUs
#   tests/run_wasm_tests.sh "[engine]"      # extra Catch2 arguments (test spec, reporter options, ...)
#   JOBS=4 tests/run_wasm_tests.sh          # number of parallel shards
#   EMSDK=/path/to/emsdk tests/run_wasm_tests.sh
#
# Works on macOS and Linux. The build directory is build-wasm/ at the repository root.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-wasm}"
EMSDK="${EMSDK:-$HOME/emsdk}"

if ! command -v emcc >/dev/null 2>&1; then
  if [ -f "$EMSDK/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
  else
    echo "emcc not found: install emsdk 6.0.13 or set EMSDK" >&2
    exit 1
  fi
fi

if command -v nproc >/dev/null 2>&1; then CPUS="$(nproc)"; else CPUS="$(sysctl -n hw.ncpu)"; fi
JOBS="${JOBS:-$CPUS}"
NODE="${NODE:-${EMSDK_NODE:-node}}"

emcmake cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_TESTS=ON >/dev/null
cmake --build "$BUILD" --target vcx3_tests -j "$CPUS"
# The emitted test runner is CommonJS; the repository's root package.json declares "type": "module", which
# Node would otherwise apply to every .js below the root.
printf '{"type":"commonjs"}\n' >"$BUILD/package.json"

TESTJS="$BUILD/tests/vcx3_tests.js"
# The repository root package.json declares "type": "module"; the emcc test bundle is CommonJS, so pin the
# module type for the build directory (Node uses the nearest package.json).
printf '{"type":"commonjs"}\n' >"$BUILD/tests/package.json"
SPEC=("~[native]")
EXTRA=("$@")
if [ ${#EXTRA[@]} -gt 0 ] && [[ "${EXTRA[0]}" != -* ]]; then
  SPEC=("${EXTRA[0]}" "~[native]")
  EXTRA=("${EXTRA[@]:1}")
fi

LOGDIR="$(mktemp -d)"
trap 'rm -rf "$LOGDIR"' EXIT
pids=()
for ((i = 0; i < JOBS; i++)); do
  "$NODE" "$TESTJS" "${SPEC[@]}" --colour-mode none --order lex --shard-count "$JOBS" --shard-index "$i" ${EXTRA[@]+"${EXTRA[@]}"} \
    >"$LOGDIR/shard$i.log" 2>&1 &
  pids+=($!)
done
status=0
for ((i = 0; i < JOBS; i++)); do
  if ! wait "${pids[$i]}"; then status=1; fi
done
for ((i = 0; i < JOBS; i++)); do
  log="$LOGDIR/shard$i.log"
  if grep -qE "FAILED|failed" "$log"; then cat "$log"; fi
  line="$(grep -E "^(All tests passed|test cases:)" "$log" | tail -1 || true)"
  echo "shard $i: ${line:-no summary}"
done
total_a=0; total_c=0
for ((i = 0; i < JOBS; i++)); do
  read -r a c < <(sed -nE 's/^All tests passed \(([0-9]+) assertions? in ([0-9]+) test cases?\).*/\1 \2/p' \
    "$LOGDIR/shard$i.log" | tail -1) || true
  total_a=$((total_a + ${a:-0})); total_c=$((total_c + ${c:-0}))
done
if [ "$status" -ne 0 ]; then
  echo "WASM tests FAILED" >&2
  exit 1
fi
echo "WASM tests passed: $total_c test cases, $total_a assertions ($JOBS shards)"
