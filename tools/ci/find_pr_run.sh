#!/usr/bin/env bash
# Prints run_id=<id> of the last successful CI run of the pull request merged as
# commit $1 (SPEC §15.1). Fails when there is none, so nothing is published.
set -euo pipefail
sha="$1"
repo="${GITHUB_REPOSITORY:?}"
pr="$(gh api "repos/${repo}/commits/${sha}/pulls" --jq '.[0].number // empty')"
[ -n "$pr" ] || { echo "No pull request found for ${sha}" >&2; exit 1; }
head_sha="$(gh api "repos/${repo}/pulls/${pr}" --jq '.head.sha')"
run_id="$(gh run list --repo "${repo}" --workflow CI --event pull_request --status success \
  --json databaseId,headSha --jq "[.[] | select(.headSha == \"${head_sha}\")][0].databaseId // empty")"
[ -n "$run_id" ] || { echo "No successful CI run for pull request #${pr} at ${head_sha}" >&2; exit 1; }
echo "run_id=${run_id}"
