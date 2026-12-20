#!/usr/bin/env bash
# Runs commands in the VSX-8 Ubuntu 24.04 image (vsx8-u24, tools/dev/Dockerfile), in the current
# checkout, as you. Works from a link elsewhere on the PATH (for example ~/.local/bin/u24).
#
#   tools/dev/docker.sh build [docker build args...]   build the image
#   tools/dev/docker.sh tools/gate.sh                  the local gate (CLAUDE.md)
#   tools/dev/docker.sh <command> [args...]            any command, in the current directory
#   tools/dev/docker.sh                                interactive shell
#
# - The checkout (or worktree) is mounted at its host path, so build directories, CMake caches and
#   paths in messages are the same inside and outside. In a git worktree the main repository's .git
#   is mounted too, so git works there.
# - Host networking: `npm run web` (5173) is on the host's localhost. Playwright's servers use 5173
#   and 5174 too; VSX8_PW_PORT moves them when the host already uses those ports.
# - The named volume vsx8-u24-home keeps the container's $HOME (npm and Emscripten caches, the
#   plugin copy in ~/.vst3); `docker volume rm vsx8-u24-home` resets it. VSX8_DOCKER_VST3=1 mounts
#   your own ~/.vst3 instead, so a DAW on the host sees the Ubuntu build.
# - VSX8_IMAGE overrides the image; VSX8_DOCKER_ARGS adds docker run options (word-split).
set -euo pipefail

script="$0"
while [ -L "$script" ]; do
  link="$(readlink "$script")"
  case "$link" in /*) script="$link" ;; *) script="$(dirname "$script")/$link" ;; esac
done
repo="$(git rev-parse --show-toplevel 2>/dev/null || (cd "$(dirname "$script")/../.." && pwd))"
image="${VSX8_IMAGE:-vsx8-u24}"

if [ "${1:-}" = "build" ]; then
  shift
  tar -C "$repo" -cf - tools/dev/Dockerfile tools/dev/entrypoint.sh tools/ci/linux_deps.sh |
    docker build -f tools/dev/Dockerfile -t "$image" "$@" -
  exit "${PIPESTATUS[1]}"
fi

mounts=(-v "$repo:$repo" -v vsx8-u24-home:/home/dev)
common="$(git -C "$repo" rev-parse --path-format=absolute --git-common-dir 2>/dev/null || true)"
if [ -n "$common" ] && [[ "$common" != "$repo"/* ]]; then mounts+=(-v "$common:$common"); fi
if [ "${VSX8_DOCKER_VST3:-0}" = 1 ]; then
  mkdir -p "$HOME/.vst3"
  mounts+=(-v "$HOME/.vst3:/home/dev/.vst3")
fi

workdir="$repo"
case "$PWD/" in "$repo"/*) workdir="$PWD" ;; esac

tty=()
if [ -t 0 ] && [ -t 1 ]; then tty=(-it); fi
if [ $# -eq 0 ]; then set -- bash; fi

# shellcheck disable=SC2086
exec docker run --rm "${tty[@]}" --init \
  --user "$(id -u):$(id -g)" \
  --network host --shm-size=2g \
  "${mounts[@]}" -w "$workdir" \
  -e VSX8_JOBS -e VSX8_PW_PORT -e CMAKE_GENERATOR -e VSX8_UPDATE_GOLDENS -e VSX8_TEST_SHARDS \
  ${VSX8_DOCKER_ARGS:-} \
  "$image" "$@"
