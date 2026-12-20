#!/usr/bin/env bash
# Signs the Windows Standalone executable and the VST3 binary (SPEC §15.1). CI runs
# it only when the secrets exist: WINDOWS_CERT_PFX (base64 .pfx), WINDOWS_CERT_PASSWORD.
set -euo pipefail
build="$1"
art="${build}/plugin/VSX8_artefacts/Release"
echo "$WINDOWS_CERT_PFX" | base64 --decode > "$RUNNER_TEMP/cert.pfx"
signtool="$(ls "/c/Program Files (x86)/Windows Kits/10/bin/"*/x64/signtool.exe | sort | tail -1)"
"$signtool" sign //f "$RUNNER_TEMP/cert.pfx" //p "$WINDOWS_CERT_PASSWORD" //fd SHA256 \
  //tr http://timestamp.digicert.com //td SHA256 \
  "$art/Standalone/VSX-8.exe" "$art/VST3/VSX-8.vst3/Contents/x86_64-win/VSX-8.vst3"
