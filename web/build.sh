#!/usr/bin/env bash
# The web build (SPEC §15.2): compiles vtx3_core + web/worklet.cpp with the pinned emcc 6.0.13
# (-O3 -msimd128 -sAUDIO_WORKLET -sWASM_WORKERS and the R-E14 determinism flags) and copies the page module,
# all into ui/public/ (gitignored), where `npm run web` serves them next to index.html:
#
#   ui/public/vtx3-core.js, vtx3-core.wasm   the core as a Wasm Audio Worklet module (emscripten output)
#   ui/public/vtx3-web*.js                   the page module the UI imports (web/page/)
#
# Usage (macOS and Linux):
#   web/build.sh
#   EMSDK=/path/to/emsdk JOBS=4 web/build.sh
#   BUILD_DIR=/tmp/vtx3-web web/build.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build-wasm-web}"
OUT="$ROOT/ui/public"
EMSDK="${EMSDK:-$HOME/emsdk}"
JOBS="${JOBS:-8}"
EMCC_PIN="6.0.13"

if ! command -v emcc >/dev/null 2>&1; then
  if [ -f "$EMSDK/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "$EMSDK/emsdk_env.sh" >/dev/null 2>&1
  fi
fi
if ! command -v emcc >/dev/null 2>&1; then
  echo "web/build.sh: emcc not found. Install emsdk $EMCC_PIN (./emsdk install $EMCC_PIN && ./emsdk activate $EMCC_PIN)" >&2
  echo "             in ~/emsdk, or set EMSDK to its directory." >&2
  exit 1
fi
EMCC_VERSION="$(emcc --version | head -1 | sed -nE 's/.* ([0-9]+\.[0-9]+\.[0-9]+).*/\1/p')"
if [ "$EMCC_VERSION" != "$EMCC_PIN" ]; then
  echo "web/build.sh: emcc $EMCC_PIN is required (found ${EMCC_VERSION:-unknown}); run ./emsdk activate $EMCC_PIN" >&2
  exit 1
fi

GENERATOR=()
if command -v ninja >/dev/null 2>&1; then GENERATOR=(-G Ninja); fi

mkdir -p "$OUT"
emcmake cmake -S "$ROOT" -B "$BUILD" "${GENERATOR[@]}" \
  -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_WEB=ON -DVTX3_BUILD_TESTS=OFF -DVTX3_WEB_OUT="$OUT" >/dev/null
cmake --build "$BUILD" --target vtx3_web -j "$JOBS"

# The page module (plain ES modules, no bundling step).
cp "$ROOT"/web/page/vtx3-web*.js "$OUT/"

for f in vtx3-core.js vtx3-core.wasm vtx3-web.js; do
  [ -f "$OUT/$f" ] || { echo "web/build.sh: $OUT/$f was not produced" >&2; exit 1; }
done
echo "web/build.sh: emcc $EMCC_VERSION -> ui/public/ ($(wc -c <"$OUT/vtx3-core.wasm" | tr -d ' ') bytes of WebAssembly)"
