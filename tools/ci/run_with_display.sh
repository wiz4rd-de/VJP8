#!/usr/bin/env bash
# Runs a command under xvfb on Linux without a display; directly elsewhere.
set -euo pipefail
if [ "$(uname -s)" = "Linux" ] && [ -z "${DISPLAY:-}" ]; then
  exec xvfb-run -a -s "-screen 0 1920x1080x24" "$@"
fi
exec "$@"
