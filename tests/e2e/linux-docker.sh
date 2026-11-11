#!/usr/bin/env bash
# The Playwright suite on Linux x86_64 in Docker (SPEC §13: "UI criteria run with Playwright against the web build
# in Chromium and WebKit on Linux"), the only way to check the Linux criteria, above all the AC-SC1 baselines in
# tests/e2e/__screenshots__/chromium-linux/, from a Mac. It runs the same commands as the CI job `web`.
#
# The image is Playwright's own for the pinned @playwright/test (1.65.0, Ubuntu 24.04, its Chromium and WebKit
# builds), pinned by digest and run as linux/amd64 (CI runners are x86_64; Apple silicon emulates it). The WASM is
# built on the host by web/build.sh (its output is platform-independent). The script copies the working tree
# (tracked and untracked files that are not ignored, plus the WASM build in ui/public/, without node_modules, whose
# native binaries belong to the host) into a fresh container, runs `npm ci` there and then:
#
#   tests/e2e/linux-docker.sh                  the whole suite, Chromium and WebKit: `npm run test:e2e` (dev server),
#                                              then VCX3_E2E_PREVIEW=1 (production bundle), then npm run check:dist
#   tests/e2e/linux-docker.sh --update-sc1     regenerates the Chromium-on-Linux AC-SC1 baselines that differ
#                                              (`--update-snapshots`) and copies them into
#                                              tests/e2e/__screenshots__/chromium-linux/
#   tests/e2e/linux-docker.sh -- -g AC-F5.1    extra arguments after `--` go to every `playwright test` run
#
# Environment: VCX3_E2E_WORKERS (Playwright workers, default 4 as in playwright.config.ts), VCX3_DOCKER_OUT (where
# the Playwright results are copied, default test-results/linux-docker/), VCX3_DOCKER_IMAGE (another image).
# Needs Docker (Docker Desktop on macOS) and network access for the image pull and `npm ci` only.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# mcr.microsoft.com/playwright:v1.65.0-noble, multi-platform index digest (DECISIONS.md, "Web build").
IMAGE="${VCX3_DOCKER_IMAGE:-mcr.microsoft.com/playwright:v1.65.0-noble@sha256:6e3fb709361521eb27161606e6da6d2674e5e89fa16516cb37d6fdd91372273d}"
OUT="${VCX3_DOCKER_OUT:-$ROOT/test-results/linux-docker}"
SHOTS="tests/e2e/__screenshots__/chromium-linux"

mode=suite
extra=()
while [ $# -gt 0 ]; do
  case "$1" in
    --update-sc1) mode=update-sc1 ;;
    --) shift; extra=("$@"); break ;;
    -h | --help) sed -n '2,21p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "linux-docker.sh: unknown argument $1 (see --help)" >&2; exit 2 ;;
  esac
  shift
done

command -v docker >/dev/null 2>&1 || { echo "linux-docker.sh: docker not found" >&2; exit 1; }
docker info >/dev/null 2>&1 || { echo "linux-docker.sh: the Docker daemon is not running" >&2; exit 1; }
for f in vcx3-core.js vcx3-core.wasm vcx3-web.js vcx3-web-engine.js; do
  [ -f "$ROOT/ui/public/$f" ] || { echo "linux-docker.sh: ui/public/$f is missing; run web/build.sh first" >&2; exit 1; }
done

stage="$(mktemp -d "${TMPDIR:-/tmp}/vcx3-linux-docker.XXXXXX")"
cid=""
cleanup() {
  [ -n "$cid" ] && docker rm -f "$cid" >/dev/null 2>&1
  rm -rf "$stage"
}
trap cleanup EXIT

# The working tree without ignored files and without submodules (the e2e suite needs no JUCE), plus the WASM build.
(
  cd "$ROOT"
  {
    git ls-files -z --cached --others --exclude-standard
    for f in ui/public/vcx3-*.js ui/public/vcx3-core.wasm; do printf '%s\0' "$f"; done
  } | while IFS= read -r -d '' f; do
    [ -f "$f" ] && printf '%s\0' "$f"
  done | tar -c --null --no-recursion -T - -f - | tar -x -C "$stage" -f -
)

inner='set -uo pipefail
cd /work
npm ci --no-audit --no-fund || exit 1
pw="npx playwright test -c tests/e2e/playwright.config.ts"
if [ "$VCX3_MODE" = update-sc1 ]; then
  npm run build || exit 1
  $pw --project chromium -g AC-SC1 --update-snapshots --output test-results/update-sc1 "$@"
  exit $?
fi
status=0
echo "=== e2e against npm run web (dev server) ==="
npm run test:e2e -- --output test-results/dev "$@" || status=1
echo "=== e2e against the production bundle (npm run preview) ==="
VCX3_E2E_PREVIEW=1 $pw --output test-results/preview "$@" || status=1
echo "=== AC-SC3: npm run check:dist ==="
npm run check:dist || status=1
exit $status'

docker_env=(-e "VCX3_MODE=$mode" -e "CI=1")
[ -n "${VCX3_E2E_WORKERS:-}" ] && docker_env+=(-e "VCX3_E2E_WORKERS=$VCX3_E2E_WORKERS")

echo "linux-docker.sh: $IMAGE (linux/amd64), mode $mode"
cid="$(docker create --platform linux/amd64 --init --ipc=host -w /work "${docker_env[@]}" "$IMAGE" \
  bash -c "$inner" bash ${extra[@]+"${extra[@]}"})"
docker cp "$stage/." "$cid:/work" >/dev/null
status=0
docker start -a "$cid" || status=$?

mkdir -p "$OUT"
rm -rf "$OUT/test-results"
docker cp "$cid:/work/test-results" "$OUT/test-results" >/dev/null 2>&1 || true
if [ "$mode" = update-sc1 ]; then
  mkdir -p "$ROOT/$SHOTS"
  docker cp "$cid:/work/$SHOTS/." "$ROOT/$SHOTS" >/dev/null
  echo "linux-docker.sh: baselines in $SHOTS:"
  (cd "$ROOT" && git status --short -- "$SHOTS")
fi
echo "linux-docker.sh: Playwright results in $OUT/test-results (exit status $status)"
exit "$status"
