#!/usr/bin/env bash
# Builds the Linux VST3 and the standalone app in Docker, UI bundle included. The host needs only bash and Docker:
# no Node.js, compiler or development packages.
#
# Usage: tools/docker-build.sh [--no-install]
#   --no-install   leave ~/.vst3 alone (by default the VST3 is installed there, as a native build does)
#
# The result is in build-docker/plugin/VTX3_artefacts/Release/ (VST3/VTX-3.vst3, Standalone/VTX-3). The container
# mounts the repository at its own path and runs as your user, so all files belong to you and the next run only
# rebuilds what changed. It uses its own node_modules (build-docker/node_modules). At the end the script reports
# libraries that the plugin needs and this system lacks.
#
# This is a release build without tests; tools/linux-docker-check.sh runs the tests in the same image.
#
# Environment:
#   JOBS              parallel build jobs (default: all CPUs, capped by the memory, ~1.5 GB per job)
#   DOCKER_RUN_ARGS   extra `docker run` arguments, e.g. a company CA behind a TLS-intercepting proxy:
#                     "-v /path/ca.pem:/etc/ssl/certs/ca-certificates.crt:ro"
#   DOCKER_BUILD_ARGS extra `docker build` arguments for the image
#   HTTP(S)_PROXY and NO_PROXY are passed on when set.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build-docker"
ARTEFACTS="$BUILD/plugin/VTX3_artefacts/Release"

install=1
for arg in "$@"; do
  case "$arg" in
    --no-install) install=0 ;;
    -h | --help) sed -n '2,/^set -/p' "${BASH_SOURCE[0]}" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
    *) echo "docker-build: unknown argument $arg (see --help)" >&2; exit 2 ;;
  esac
done
[ "$(uname -s)" = Linux ] || {
  echo "docker-build: builds plugins for a Linux host; build natively on $(uname -s) (README)" >&2
  exit 2
}

IMAGE="$("$ROOT/tools/docker-image.sh")"

if [ -z "${JOBS:-}" ]; then
  JOBS="$(nproc)"
  mem_jobs=$(($(sed -nE 's/^MemTotal: +([0-9]+) kB/\1/p' /proc/meminfo) / 1500000))
  [ "$mem_jobs" -lt 1 ] && mem_jobs=1
  [ "$mem_jobs" -lt "$JOBS" ] && JOBS="$mem_jobs"
fi

# label=disable: SELinux hosts (Fedora) otherwise deny access to the mounted repository.
args=(--rm --init --security-opt label=disable --env HOME=/tmp --workdir "$ROOT"
  --volume "$ROOT:$ROOT" --volume "$BUILD/node_modules:$ROOT/node_modules")
# Rootless Docker maps root in the container to the host user already.
if ! docker info --format '{{.SecurityOptions}}' | grep -q rootless; then args+=(--user "$(id -u):$(id -g)"); fi
if [ -t 0 ] && [ -t 1 ]; then args+=(-it); fi
for var in HTTP_PROXY HTTPS_PROXY NO_PROXY http_proxy https_proxy no_proxy; do
  if [ -n "${!var:-}" ]; then args+=(--env "$var"); fi
done
# shellcheck disable=SC2206  # split into words on purpose
args+=(${DOCKER_RUN_ARGS:-})

# Mount points that Docker would otherwise create as root.
mkdir -p "$BUILD/node_modules" "$ROOT/node_modules"

echo "docker-build: $IMAGE, $JOBS jobs"
# shellcheck disable=SC2016  # expanded in the container
docker run "${args[@]}" "$IMAGE" bash -euc '
  cmake -S . -B "$1" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVTX3_BUILD_PLUGIN=ON -DVTX3_BUILD_TESTS=OFF
  cmake --build "$1" -j "$2"
' bash "$BUILD" "$JOBS"
rmdir "$ROOT/node_modules" 2> /dev/null || true  # only when empty, i.e. created above

VST3="$ARTEFACTS/VST3/VTX-3.vst3"
STANDALONE="$ARTEFACTS/Standalone/VTX-3"
if [ "$install" -eq 1 ]; then
  mkdir -p "$HOME/.vst3"
  rm -rf "$HOME/.vst3/VTX-3.vst3"
  cp -R "$VST3" "$HOME/.vst3/"
fi

echo
echo "VST3:       $VST3"
[ "$install" -eq 1 ] && echo "installed:  $HOME/.vst3/VTX-3.vst3"
echo "standalone: $STANDALONE"

# What the binaries need from this system. WebKitGTK (the panel) is loaded at run time, so ldd does not list it.
missing="$(ldd "$STANDALONE" "$VST3"/Contents/*/VTX-3.so 2>&1 | grep 'not found' | sed 's/^[[:space:]]*//' | sort -u || true)"
libs="$(PATH="$PATH:/usr/sbin:/sbin" ldconfig -p 2> /dev/null || true)"
if [ -n "$libs" ] && ! grep -qE 'libwebkit2gtk-4\.(1\.so\.0|0\.so\.37)' <<< "$libs"; then
  missing+="${missing:+$'\n'}WebKitGTK for the panel (Debian/Ubuntu: libwebkit2gtk-4.1-0, Fedora: webkit2gtk4.1, Arch: webkit2gtk-4.1)"
fi
if [ -n "$missing" ]; then
  echo
  echo "warning: VTX-3 will not run properly on this system, which lacks:"
  echo "  ${missing//$'\n'/$'\n'  }"
  if grep -q GLIBC <<< "$missing"; then
    echo "  (built on Ubuntu 24.04, which has a newer glibc or libstdc++: build natively here instead, see README)"
  fi
fi
