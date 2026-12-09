#!/usr/bin/env bash
# Prints the CHANGELOG.md section of a release, without its heading, as the GitHub release notes
# (D-112). The version defaults to VERSION. Fails if CHANGELOG.md has no released section
# "## <version> (<date>)" for it, or if that section is still marked unreleased or is empty.
set -euo pipefail
cd "$(dirname "$0")/../.."
version="${1:-$(tr -d '[:space:]' < VERSION)}"
changelog="${VJP8_CHANGELOG:-CHANGELOG.md}"

heading="$(grep -m1 "^## ${version//./\\.} (" "$changelog" || true)"
if [ -z "$heading" ]; then
  echo "${changelog} has no section \"## ${version} (<date>)\": add it before releasing." >&2
  exit 1
fi
if printf '%s' "$heading" | grep -qi 'unreleased'; then
  echo "${changelog}: the ${version} section is still marked unreleased: give it the release date." >&2
  exit 1
fi

# The lines between this heading and the next "## ", without leading and trailing blank lines.
notes="$(awk -v h="$heading" '
  $0 == h { on = 1; next }
  on && /^## / { exit }
  on && NF == 0 && n == 0 { next }
  on { buf[++n] = $0; if (NF) last = n }
  END { for (i = 1; i <= last; i++) print buf[i] }
' "$changelog")"
if [ -z "$(printf '%s' "$notes" | tr -d '[:space:]')" ]; then
  echo "${changelog}: the ${version} section is empty." >&2
  exit 1
fi
printf '%s\n' "$notes"
