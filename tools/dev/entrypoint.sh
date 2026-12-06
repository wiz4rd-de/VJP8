#!/usr/bin/env bash
# Entry point of the vjp8-u24 image: names the running uid, activates emsdk, starts Xvfb, runs the command.
set -euo pipefail

# docker.sh runs the image as the host user's uid and gid; give them names (dev) if they have none.
uid="$(id -u)"
gid="$(id -g)"
if ! getent group "$gid" >/dev/null; then echo "dev:x:$gid:" >> /etc/group; fi
if ! getent passwd "$uid" >/dev/null; then echo "dev:x:$uid:$gid:dev:$HOME:/bin/bash" >> /etc/passwd; fi

# shellcheck disable=SC1091
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
# emsdk_env puts its own Node first; the tests use Node 22 from /usr/local/bin, as CI does.
export PATH="/usr/local/bin:$PATH"
export EM_CACHE="$HOME/.cache/emscripten"
mkdir -p "$EM_CACHE"

# A virtual display for the plugin tests, pluginval and Playwright, so the gate's commands need no
# wrapper (tools/ci/run_with_display.sh sees DISPLAY and runs directly). Only the socket file in the
# container's /tmp: no TCP and no abstract socket, which with --network host would be shared with the
# host and with other containers.
if [ -z "${DISPLAY:-}" ]; then
  Xvfb :99 -screen 0 1920x1080x24 -nolisten tcp -nolisten local >/tmp/xvfb.log 2>&1 &
  export DISPLAY=:99
  for _ in $(seq 100); do
    [ -e /tmp/.X11-unix/X99 ] && break
    sleep 0.05
  done
fi

exec "$@"
