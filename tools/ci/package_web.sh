#!/usr/bin/env bash
# Packages the web build (SPEC §15.1, §15.2): ui/dist with vjp8.wasm and its loader, plus the
# licence notices, as dist/vjp8-<VERSION>-Web.zip. Run after web/build.sh and `npm --prefix ui run build`.
# The page must be served with COOP/COEP (§15.2), e.g. by `npm run preview` or any server that sets
#   Cross-Origin-Opener-Policy: same-origin
#   Cross-Origin-Embedder-Policy: require-corp
# Usage: tools/ci/package_web.sh
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
version="$(tr -d '[:space:]' < VERSION)"
dist="ui/dist"
for f in index.html vjp8.wasm vjp8.js; do
  [ -f "$dist/$f" ] || { echo "missing $dist/$f: run web/build.sh, then npm --prefix ui run build" >&2; exit 1; }
done
name="vjp8-${version}-Web"
stage="build-package-web/$name"
rm -rf build-package-web
mkdir -p "$stage" dist
cp -R "$dist"/. "$stage/"
cp docs/LICENSES.md "$stage/LICENSES.md"
cp LICENSE "$stage/LICENSE"
zip="$root/dist/$name.zip"
rm -f "$zip"
if command -v zip >/dev/null 2>&1; then
  (cd build-package-web && zip -qr "$zip" "$name")
else
  (cd build-package-web && "$(command -v python3 || command -v python)" -m zipfile -c "$zip" "$name")
fi
rm -rf build-package-web
ls -l "$zip"
