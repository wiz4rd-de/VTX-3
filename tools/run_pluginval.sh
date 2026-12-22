#!/usr/bin/env bash
# AC-PL1: validates the built plugin with pluginval at strictness 5 — the VST3 on every OS, the AU on macOS.
#
# pluginval (GPL-3) is a separate tool: this script downloads the pinned release into .cache/pluginval/
# (git-ignored), checks its SHA-256 and runs it. It is never committed, vendored or linked.
#
# Usage: tools/run_pluginval.sh [build-dir] [format...]
#   build-dir  CMake build directory with VTX3_BUILD_PLUGIN=ON (default: build-plugin)
#   format     VST3 and/or AU (default: VST3, plus AU on macOS)
# Environment: PLUGINVAL_STRICTNESS (default 5), PLUGINVAL_EXTRA_ARGS (e.g. --skip-gui-tests), PLUGINVAL
#   (use this pluginval binary instead of downloading one). Linux needs a display (xvfb-run).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# Version and SHA-256 per OS are AudioPluginsCore's pins.
PINS="$("$ROOT/tools/fetch_core.sh")/cmake/CoreVersions.cmake"
pin() { sed -nE "s/^set\($1 +\"([^\"]+)\"\).*/\1/p" "$PINS"; }
VERSION="$(pin TEMPLATE_PLUGINVAL_VERSION)"
BUILD="${1:-$ROOT/build-plugin}"
[ $# -gt 0 ] && shift
STRICTNESS="${PLUGINVAL_STRICTNESS:-5}"

case "$(uname -s)" in
  Darwin) OS=macOS; BIN_REL="pluginval.app/Contents/MacOS/pluginval" ;;
  Linux) OS=Linux; BIN_REL="pluginval" ;;
  MINGW* | MSYS* | CYGWIN*) OS=Windows; BIN_REL="pluginval.exe" ;;
  *) echo "run_pluginval: unsupported OS $(uname -s)" >&2; exit 2 ;;
esac

if [ $# -gt 0 ]; then
  FORMATS=("$@")
elif [ "$OS" = macOS ]; then
  FORMATS=(VST3 AU)
else
  FORMATS=(VST3)
fi

sha256() {
  if command -v sha256sum > /dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

if [ -n "${PLUGINVAL:-}" ]; then
  BIN="$PLUGINVAL"
else
  CACHE="$ROOT/.cache/pluginval/$VERSION"
  BIN="$CACHE/$BIN_REL"
  if [ ! -x "$BIN" ]; then
    mkdir -p "$CACHE"
    ZIP="$CACHE/pluginval_$OS.zip"
    URL="https://github.com/Tracktion/pluginval/releases/download/$VERSION/pluginval_$OS.zip"
    echo "run_pluginval: downloading pluginval $VERSION ($OS)"
    curl -fsSL -o "$ZIP" "$URL"
    want="$(pin "TEMPLATE_PLUGINVAL_SHA256_$OS")"
    got="$(sha256 "$ZIP")"
    if [ "$got" != "$want" ]; then
      echo "run_pluginval: SHA-256 mismatch for $ZIP: $got" >&2
      rm -f "$ZIP"
      exit 2
    fi
    if command -v unzip > /dev/null 2>&1; then
      unzip -q -o "$ZIP" -d "$CACHE"
    else  # Git Bash on Windows has no unzip; CMake is needed for the build anyway
      (cd "$CACHE" && cmake -E tar xf "$(basename "$ZIP")")
    fi
    chmod +x "$BIN" 2> /dev/null || true
  fi
fi

# <build>/plugin/VTX3_artefacts/<config>/VST3/VTX-3.vst3 (config: Release, Debug, ...)
VST3_BUNDLE="$(find "$BUILD/plugin/VTX3_artefacts" -mindepth 3 -maxdepth 3 -type d -name VTX-3.vst3 -path "*/VST3/*" | head -n 1)"
if [ -z "$VST3_BUNDLE" ]; then
  echo "run_pluginval: no plugin artefacts under $BUILD/plugin/VTX3_artefacts; build VTX3_VST3 / VTX3_AU first" >&2
  exit 2
fi

LOGS="$BUILD/pluginval"
mkdir -p "$LOGS"
status=0
for fmt in "${FORMATS[@]}"; do
  case "$fmt" in
    VST3) PLUGIN="$VST3_BUNDLE" ;;
    # The AU is validated where hosts find it (COPY_PLUGIN_AFTER_BUILD installs it).
    AU) PLUGIN="$HOME/Library/Audio/Plug-Ins/Components/VTX-3.component" ;;
    *) echo "run_pluginval: unknown format $fmt" >&2; exit 2 ;;
  esac
  if [ ! -e "$PLUGIN" ]; then
    echo "run_pluginval: $PLUGIN not found" >&2
    status=1
    continue
  fi
  echo "run_pluginval: pluginval $VERSION, strictness $STRICTNESS, $fmt: $PLUGIN"
  # shellcheck disable=SC2086
  if "$BIN" --strictness-level "$STRICTNESS" --validate-in-process --output-dir "$LOGS" \
      ${PLUGINVAL_EXTRA_ARGS:-} --validate "$PLUGIN"; then
    echo "run_pluginval: $fmt PASSED"
  else
    echo "run_pluginval: $fmt FAILED" >&2
    status=1
  fi
done
exit $status
