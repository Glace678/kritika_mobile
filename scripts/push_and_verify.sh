#!/usr/bin/env bash
# Refuse drift, invoke the strict remote guard, and read back exactly one SHA.
set -euo pipefail
[[ $# -eq 2 ]] || { echo 'usage: push_and_verify.sh <branch> <expected 40-char commit SHA>' >&2; exit 64; }
branch=$1; expected=$2
[[ $expected =~ ^[0-9a-f]{40}$ ]] || { echo 'invalid expected SHA' >&2; exit 65; }
script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
"$script_dir/guard_git_remote.sh" --check-only "$branch"
local_sha="$(git rev-parse --verify "refs/heads/$branch^{commit}")"
[[ $local_sha == "$expected" ]] || { echo "local branch advanced/mismatched; refusing push" >&2; exit 66; }
"$script_dir/guard_git_remote.sh" "$branch" "$expected"
# Guard ensures fetch/push URLs are identical to the sole approved remote.
receipt="$(git -c http.followRedirects=false ls-remote --exit-code --refs origin "refs/heads/$branch")"
[[ $receipt == "$expected"$'\t'"refs/heads/$branch" ]] || { echo "remote readback mismatch; no PASS recorded" >&2; exit 67; }
[[ "$(git rev-parse --verify "refs/heads/$branch^{commit}")" == "$expected" ]] || { echo 'local branch advanced during checkpoint' >&2; exit 68; }
printf '[GIT READBACK PASS] %s %s\n' "$branch" "$expected"
