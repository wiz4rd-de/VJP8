#!/usr/bin/env bash
# Fails if the release tag v<VERSION> already exists (SPEC §15.1): every release raises VERSION.
set -euo pipefail
cd "$(dirname "$0")/../.."
version="$(tr -d '[:space:]' < VERSION)"
git fetch --tags --quiet origin || true
if git rev-parse -q --verify "refs/tags/v${version}" >/dev/null; then
  echo "Tag v${version} already exists: raise VERSION before releasing." >&2
  exit 1
fi
echo "Tag v${version} is free."
