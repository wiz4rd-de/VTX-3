#!/usr/bin/env bash
# Prints the name of the Linux build image (docker/Dockerfile) and builds it first when it does not exist yet.
# The tag is a hash of the Dockerfile and the platform, so a changed Dockerfile gives a new image.
#
# Usage: tools/docker-image.sh [platform]     e.g. linux/amd64 (default: the Docker host's own)
# Environment: DOCKER_BUILD_ARGS (extra `docker build` arguments); HTTP(S)_PROXY and NO_PROXY are passed on.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PLATFORM="${1:-}"
DOCKERFILE="$ROOT/docker/Dockerfile"

command -v docker > /dev/null || { echo "docker-image: docker not found" >&2; exit 2; }
docker info > /dev/null 2>&1 || {
  echo "docker-image: cannot reach the Docker daemon; is it running, and may $(id -un) use it (group docker)?" >&2
  exit 2
}

if command -v sha256sum > /dev/null; then hash_cmd=(sha256sum); else hash_cmd=(shasum -a 256); fi
IMAGE="vtx3-linux:$({ echo "$PLATFORM"; cat "$DOCKERFILE"; } | "${hash_cmd[@]}" | cut -c1-12)"

if ! docker image inspect "$IMAGE" > /dev/null 2>&1; then
  echo "docker-image: building $IMAGE (once, takes a few minutes)" >&2
  args=()
  [ -n "$PLATFORM" ] && args+=(--platform "$PLATFORM")
  for var in HTTP_PROXY HTTPS_PROXY NO_PROXY http_proxy https_proxy no_proxy; do
    if [ -n "${!var:-}" ]; then args+=(--build-arg "$var"); fi
  done
  # shellcheck disable=SC2206  # split into words on purpose
  args+=(${DOCKER_BUILD_ARGS:-})
  docker build ${args[@]+"${args[@]}"} -t "$IMAGE" - < "$DOCKERFILE" >&2
fi
echo "$IMAGE"
