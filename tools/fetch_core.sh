#!/usr/bin/env bash
# Fetches the pinned AudioPluginsCore release (cmake/Versions.cmake) into the dependency cache and prints its
# directory. With --juce also the JUCE release that it pins. For the scripts and checks that need them without
# a CMake configure; a configure uses the same checkouts, and fetches them itself when they are missing.
#
# Usage: tools/fetch_core.sh [--juce]
# Environment, as in CMake: TEMPLATE_DEPS_CACHE_DIR (default .cache/deps), TEMPLATE_CORE_SOURCE_DIR (use this
#   AudioPluginsCore checkout instead of the pinned release).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEPS="${TEMPLATE_DEPS_CACHE_DIR:-$ROOT/.cache/deps}"

cmake_set() {  # file, variable: the value of set(VARIABLE "value")
  local value
  value="$(sed -nE "s/^set\\($2 +\"([^\"]+)\"\\).*/\\1/p" "$1")"
  [ -n "$value" ] || { echo "fetch_core: $2 not found in $1" >&2; exit 2; }
  printf '%s\n' "$value"
}

fetch() {  # url, tag, directory (complete once it holds .template-fetch-complete, as for CMake)
  [ -e "$3/.template-fetch-complete" ] && return
  echo "fetch_core: $1 $2" >&2
  mkdir -p "$DEPS"
  rm -rf "$3.tmp"
  git -c advice.detachedHead=false clone -q --depth 1 --branch "$2" "$1" "$3.tmp" >&2
  touch "$3.tmp/.template-fetch-complete"
  rm -rf "$3"
  mv "$3.tmp" "$3"
}

if [ -n "${TEMPLATE_CORE_SOURCE_DIR:-}" ]; then
  CORE="$TEMPLATE_CORE_SOURCE_DIR"
else
  url="$(cmake_set "$ROOT/cmake/Versions.cmake" TEMPLATE_CORE_REPOSITORY)"
  tag="$(cmake_set "$ROOT/cmake/Versions.cmake" TEMPLATE_CORE_VERSION)"
  CORE="$DEPS/AudioPluginsCore-$tag"
  fetch "$url" "$tag" "$CORE"
fi
if [ "${1:-}" = --juce ]; then
  juce="$(cmake_set "$CORE/cmake/CoreVersions.cmake" TEMPLATE_JUCE_VERSION)"
  fetch https://github.com/juce-framework/JUCE.git "$juce" "$DEPS/JUCE-$juce"
fi
printf '%s\n' "$CORE"
