#!/usr/bin/env bash
# Signs (Developer ID, hardened runtime) and notarises the macOS Standalone, VST3
# and AU bundles in place (SPEC §15.1). CI runs it only when the secrets exist:
#   APPLE_DEVELOPER_ID_CERT (base64 .p12), APPLE_DEVELOPER_ID_CERT_PASSWORD,
#   APPLE_SIGNING_IDENTITY, APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD.
set -euo pipefail
build="$1"
art="${build}/plugin/VSX8_artefacts/Release"
keychain="$RUNNER_TEMP/vsx8-signing.keychain-db"
kpass="$(uuidgen)"
echo "$APPLE_DEVELOPER_ID_CERT" | base64 --decode > "$RUNNER_TEMP/cert.p12"
security create-keychain -p "$kpass" "$keychain"
security set-keychain-settings -lut 21600 "$keychain"
security unlock-keychain -p "$kpass" "$keychain"
security import "$RUNNER_TEMP/cert.p12" -P "$APPLE_DEVELOPER_ID_CERT_PASSWORD" -A -t cert -f pkcs12 -k "$keychain"
security list-keychain -d user -s "$keychain"
security set-key-partition-list -S apple-tool:,apple: -s -k "$kpass" "$keychain" >/dev/null
for bundle in "$art/Standalone/VSX-8.app" "$art/VST3/VSX-8.vst3" "$art/AU/VSX-8.component"; do
  codesign --force --deep --timestamp --options runtime --sign "$APPLE_SIGNING_IDENTITY" "$bundle"
  ditto -c -k --keepParent "$bundle" "$RUNNER_TEMP/notarise.zip"
  xcrun notarytool submit "$RUNNER_TEMP/notarise.zip" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
    --password "$APPLE_APP_PASSWORD" --wait
  xcrun stapler staple "$bundle"
done
