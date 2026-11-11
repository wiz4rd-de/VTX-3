#!/usr/bin/env bash
# Linux check in Docker: runs the README's Ubuntu 24.04 commands in a clean x86_64 container, so the Linux
# criteria (AC-B1 on Ubuntu, the cross-OS AC-E1.3 golden hashes, AC-PL1 for the Linux VST3) can be checked from
# a macOS host (or any host with bash, git and Docker). CI (.github/workflows/ci.yml) remains the reference.
#
# Usage: tools/linux-docker-check.sh [step...]
#   core         GCC (Ubuntu's default compiler): core build + the full core ctest (default step)
#   core-clang   the same with Ubuntu's clang
#   plugin       plugin and standalone build (webkit2gtk-4.1), the plugin ctest and pluginval (VST3,
#                strictness 5), both under xvfb-run
#   all          core core-clang plugin
#
# Environment:
#   JOBS            parallel build and test jobs (default 8; capped by the container's memory, ~1.5 GB per job)
#   PLATFORM        Docker platform (default linux/amd64, as the GitHub ubuntu-24.04 runners; on Apple silicon
#                   Docker Desktop runs it with Rosetta)
#   LOG_DIR         where the log of each run goes (default build-linux-docker/ at the repository root)
#
# The container gets a copy of the working tree (tracked and untracked files, no ignored ones, so no host
# build directories) and the JUCE submodule at the pinned commit: copied from third_party/JUCE when that
# checkout is at the pinned commit, otherwise fetched from GitHub inside the container. The image is
# ubuntu:24.04 pinned by digest with the README's packages, clang, curl and unzip (tools/run_pluginval.sh)
# and Node.js from nodejs.org (pinned version and SHA-256); it is tagged vcx3-linux-check:<hash of its
# definition> and reused. Nothing is written to the host except the log.
#
# Inside the container this script runs itself with --inside.
set -euo pipefail

UBUNTU_IMAGE="ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852"
NODE_VERSION="22.23.4"
NODE_SHA256="1805bcd35e6815559bd2eb97db438d3fdb0eb3a5e6a977b7c1badca76337e9ce"  # node-v22.23.4-linux-x64.tar.xz
JUCE_URL="https://github.com/juce-framework/JUCE.git"

# ------------------------------------------------------------------------------------------------------------
# Inside the container (/src is the copy of the repository).
if [ "${1:-}" = "--inside" ]; then
  shift
  cd /src
  JOBS="${JOBS:-8}"
  mem_kb="$(sed -nE 's/^MemTotal: +([0-9]+) kB/\1/p' /proc/meminfo)"
  mem_jobs=$((mem_kb / 1500000))
  [ "$mem_jobs" -lt 1 ] && mem_jobs=1
  if [ "$mem_jobs" -lt "$JOBS" ]; then
    echo "linux-docker-check: $((mem_kb / 1024)) MB of memory: $mem_jobs jobs instead of $JOBS"
    JOBS="$mem_jobs"
  fi
  git config --global --add safe.directory '*'
  if [ ! -f third_party/JUCE/CMakeLists.txt ]; then
    echo "== JUCE $JUCE_SHA from $JUCE_URL"
    git init -q third_party/JUCE
    git -C third_party/JUCE fetch -q --depth 1 "$JUCE_URL" "$JUCE_SHA"
    git -C third_party/JUCE checkout -q FETCH_HEAD
  fi
  # The licence and branding checks read the git index (`git ls-files`): index the copy as the host's
  # working tree, with JUCE as the submodule entry (gitlink) at the pinned commit.
  git init -q .
  git add -A -- . ':!third_party/JUCE'
  git update-index --add --cacheinfo "160000,$JUCE_SHA,third_party/JUCE"
  echo "== $(uname -sm), $(. /etc/os-release && echo "$PRETTY_NAME"), $(nproc) CPUs, $((mem_kb / 1024)) MB, $JOBS jobs"
  echo "== gcc $(gcc -dumpfullversion), $(clang --version | head -1), cmake $(cmake --version | sed -n 1p | cut -d' ' -f3)," \
    "ninja $(ninja --version), node $(node --version), npm $(npm --version), python $(python3 --version | cut -d' ' -f2)"

  results=()
  status=0
  run_step() {  # name, commands...
    local name="$1" start end rc
    shift
    echo
    echo "================ $name"
    start="$(date +%s)"
    # Not `if (...)`: set -e is ignored inside a condition.
    set +e
    (set -e; "$@")
    rc=$?
    set -e
    end="$(date +%s)"
    if [ "$rc" -eq 0 ]; then
      results+=("$name: PASSED ($((end - start)) s)")
    else
      results+=("$name: FAILED, exit $rc ($((end - start)) s)")
      status=1
    fi
  }
  core_step() {  # build dir
    cmake -S . -B "$1" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_TESTS=ON
    cmake --build "$1" -j "$JOBS"
    ctest --test-dir "$1" -j "$JOBS" --output-on-failure
  }
  plugin_step() {
    cmake -S . -B build-plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCX3_BUILD_PLUGIN=ON -DVCX3_BUILD_TESTS=ON
    cmake --build build-plugin -j "$JOBS"
    xvfb-run -a ctest --test-dir build-plugin -j "$JOBS" --output-on-failure
    xvfb-run -a tools/run_pluginval.sh build-plugin
  }
  core_clang_step() {
    export CC=clang CXX=clang++
    core_step build-clang
  }
  for step in "$@"; do
    case "$step" in
      core) run_step "core (GCC)" core_step build ;;
      core-clang) run_step "core (clang)" core_clang_step ;;
      plugin) run_step "plugin (GCC, xvfb)" plugin_step ;;
      *) echo "linux-docker-check: unknown step $step" >&2; exit 2 ;;
    esac
  done
  echo
  echo "================ summary"
  printf '%s\n' "${results[@]}"
  exit "$status"
fi

# ------------------------------------------------------------------------------------------------------------
# On the host.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PLATFORM="${PLATFORM:-linux/amd64}"
JOBS="${JOBS:-8}"
LOG_DIR="${LOG_DIR:-$ROOT/build-linux-docker}"
STEPS=("$@")
[ ${#STEPS[@]} -eq 0 ] && STEPS=(core)
if [ "${STEPS[0]}" = all ]; then STEPS=(core core-clang plugin); fi
for step in "${STEPS[@]}"; do
  case "$step" in core | core-clang | plugin) ;; *) echo "linux-docker-check: unknown step $step" >&2; exit 2 ;; esac
done
command -v docker > /dev/null || { echo "linux-docker-check: docker not found" >&2; exit 2; }

JUCE_SHA="$(git -C "$ROOT" ls-files -s third_party/JUCE | awk '$1 == "160000" { print $2 }')"
[ -n "$JUCE_SHA" ] || { echo "linux-docker-check: third_party/JUCE is not a submodule entry" >&2; exit 2; }

DOCKERFILE="$(cat << EOF
FROM $UBUNTU_IMAGE
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \\
      build-essential pkg-config cmake ninja-build git python3 \\
      libasound2-dev libfreetype-dev libfontconfig1-dev \\
      libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev \\
      libgtk-3-dev libwebkit2gtk-4.1-dev xvfb xauth \\
      clang curl unzip ca-certificates xz-utils \\
    && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL -o /tmp/node.tar.xz https://nodejs.org/dist/v$NODE_VERSION/node-v$NODE_VERSION-linux-x64.tar.xz \\
    && echo "$NODE_SHA256  /tmp/node.tar.xz" | sha256sum -c - \\
    && tar -xJf /tmp/node.tar.xz -C /usr/local --strip-components=1 \\
    && rm /tmp/node.tar.xz
RUN mkdir -p /src
WORKDIR /src
EOF
)"
if command -v sha256sum > /dev/null; then hash_cmd=(sha256sum); else hash_cmd=(shasum -a 256); fi
IMAGE="vcx3-linux-check:$(printf '%s\n%s\n' "$PLATFORM" "$DOCKERFILE" | "${hash_cmd[@]}" | cut -c1-12)"
if ! docker image inspect "$IMAGE" > /dev/null 2>&1; then
  echo "linux-docker-check: building $IMAGE ($PLATFORM)"
  printf '%s\n' "$DOCKERFILE" | docker build --platform "$PLATFORM" -t "$IMAGE" -
fi

# The file list: tracked and untracked files of the working tree, without ignored files and without the
# submodule entry; plus the JUCE checkout when it is at the pinned commit.
LIST="$(mktemp)"
NAME="vcx3-linux-check-$$"
cleanup() { rm -f "$LIST"; docker rm -f "$NAME" > /dev/null 2>&1 || true; }
trap cleanup EXIT
(
  cd "$ROOT"
  git ls-files -z --cached --others --exclude-standard | while IFS= read -r -d '' f; do
    [ -f "$f" ] || [ -L "$f" ] && printf '%s\0' "$f"
  done
  if [ "$(git -C third_party/JUCE rev-parse HEAD 2> /dev/null || true)" = "$JUCE_SHA" ]; then
    git -C third_party/JUCE ls-files -z | while IFS= read -r -d '' f; do
      [ -f "third_party/JUCE/$f" ] && printf '%s\0' "third_party/JUCE/$f"
    done
  fi
) > "$LIST"
TAR_FLAGS=()
if tar --version 2> /dev/null | grep -q bsdtar; then TAR_FLAGS=(--no-mac-metadata --no-xattrs); fi

mkdir -p "$LOG_DIR"
LOG="$LOG_DIR/linux-docker-check-$(date +%Y%m%d-%H%M%S).log"
echo "linux-docker-check: $IMAGE, steps: ${STEPS[*]}, log: $LOG"
docker create --name "$NAME" --platform "$PLATFORM" --init -e JOBS="$JOBS" -e JUCE_SHA="$JUCE_SHA" \
  -e JUCE_URL="$JUCE_URL" "$IMAGE" bash /src/tools/linux-docker-check.sh --inside "${STEPS[@]}" > /dev/null
(cd "$ROOT" && COPYFILE_DISABLE=1 tar "${TAR_FLAGS[@]}" --null --no-recursion -T "$LIST" -cf -) |
  docker cp - "$NAME":/src
status=0
docker start -a "$NAME" 2>&1 | tee "$LOG" || status=$?
[ "$status" -eq 0 ] && status="$(docker inspect -f '{{.State.ExitCode}}' "$NAME")"
echo "linux-docker-check: exit $status, log: $LOG"
exit "$status"
