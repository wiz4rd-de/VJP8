#!/usr/bin/env bash
# Packages one desktop platform's release archive (SPEC §15.1, §9.2): the Standalone app and that
# platform's plugin formats, with the licence notices, as dist/vjp8-<VERSION>-<platform>.zip.
#   macOS:   VJP8.app, VJP8.vst3, VJP8.component
#   Windows: VJP8.exe, VJP8.vst3
#   Ubuntu:  VJP8 (Standalone), VJP8.vst3
# Usage: tools/ci/package_desktop.sh <build dir> <platform: macOS | Windows | Ubuntu>
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$(cd "$1" && pwd)"
platform="$2"
version="$(tr -d '[:space:]' < "$root/VERSION")"
art="$build/plugin/VJP8_artefacts"
[ -d "$art/Release" ] && art="$art/Release"
[ -d "$art" ] || { echo "no plugin build in $build (configure with -DVJP8_BUILD_PLUGIN=ON)" >&2; exit 1; }

case "$platform" in
  macOS) items=("Standalone/VJP8.app" "VST3/VJP8.vst3" "AU/VJP8.component") ;;
  Windows) items=("Standalone/VJP8.exe" "VST3/VJP8.vst3") ;;
  Ubuntu|Linux) items=("Standalone/VJP8" "VST3/VJP8.vst3") ;;
  *) echo "unknown platform $platform (macOS, Windows, Ubuntu)" >&2; exit 1 ;;
esac

name="vjp8-${version}-${platform}"
stage="$build/package/$name"
rm -rf "$build/package"
mkdir -p "$stage" "$root/dist"
for item in "${items[@]}"; do
  [ -e "$art/$item" ] || { echo "missing build output: $art/$item" >&2; exit 1; }
  cp -R "$art/$item" "$stage/"
done
cp "$root/docs/LICENSES.md" "$stage/LICENSES.md"
cp "$root/LICENSE" "$stage/LICENSE"

zip="$root/dist/$name.zip"
rm -f "$zip"
if [ "$platform" = "macOS" ]; then
  # ditto keeps the bundles' symlinks, permissions and code signatures intact (extended attributes go
  # to __MACOSX/, as with the Finder's Compress).
  ditto -c -k --sequesterRsrc --keepParent "$stage" "$zip"
elif command -v zip >/dev/null 2>&1; then
  (cd "$build/package" && zip -qry "$zip" "$name")
elif command -v 7z >/dev/null 2>&1; then
  (cd "$build/package" && 7z a -tzip -bd "$(cygpath -w "$zip" 2>/dev/null || echo "$zip")" "$name" >/dev/null)
else
  # Python's zipfile keeps the files' permissions (the Linux Standalone stays executable).
  py="$(command -v python3 || command -v python)"
  (cd "$build/package" && "$py" -m zipfile -c "$zip" "$name")
fi
ls -l "$zip"
