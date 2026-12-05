#!/usr/bin/env bash
# Release smoke test of the published web package (SPEC §15.1): served with COOP/COEP, the page gets
# past the start card (§5.7) in headless Chromium.
# Usage: tools/ci/smoke_web.sh <directory holding vjp8-<VERSION>-Web.zip>
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
packages="$(cd "$1" && pwd)"
version="$(tr -d '[:space:]' < "$root/VERSION")"
name="vjp8-${version}-Web"
zip="$(find "$packages" -name "$name.zip" | head -1)"
[ -n "$zip" ] || { echo "no $name.zip in $packages" >&2; exit 1; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
unzip -q "$zip" -d "$work"
[ -f "$work/$name/index.html" ] || { echo "the package has no $name/index.html" >&2; exit 1; }

# Playwright comes from the UI's dev dependencies.
if [ ! -d "$root/ui/node_modules/@playwright/test" ]; then
  npm ci --prefix "$root/ui"
fi
if [ "$(uname -s)" = "Linux" ]; then
  npx --prefix "$root/ui" playwright install --with-deps chromium
else
  npx --prefix "$root/ui" playwright install chromium
fi
node "$root/tools/ci/smoke_web.mjs" "$work/$name"
