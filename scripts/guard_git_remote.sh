#!/usr/bin/env bash
# Only explicitly approved branch refs may be sent to the single approved remote.
set -euo pipefail
readonly ALLOWED_REMOTE='https://github.com/Glace678/Kritika_Mobile.git'
die() { printf '[GIT GUARD] %s\n' "$*" >&2; exit 98; }
usage() { printf 'usage: %s [--check-only] <branch> [expected SHA]\n' "$0" >&2; exit 64; }
mode=push
if [[ ${1-} == --check-only ]]; then mode=check; shift; fi
[[ $# -eq 1 || $# -eq 2 ]] || usage
branch=$1
expected=${2-}
[[ -z $expected || $expected =~ ^[0-9a-f]{40}$ ]] || die 'invalid expected SHA'
case "$branch" in
  main|feat/s1-base-net-data-lua|feat/s2-combat-world-sim|feat/s3-rhi-vfx-assets|feat/s4-audio-ui-apk) ;;
  *) die "unauthorized branch: $branch";;
esac
git rev-parse --git-dir >/dev/null 2>&1 || die 'not in a repository'
# The raw and Git-resolved URLs are both checked to prevent a rewrite or extra destination.
mapfile -t remotes < <(git remote)
[[ ${#remotes[@]} -eq 1 && ${remotes[0]} == origin ]] || die 'expected exactly one remote, origin'
if git config --get-regexp '^url\..*\.(insteadof|pushinsteadof)$' >/dev/null; then
  die 'URL rewrites are prohibited (including config inherited from includes/global/system)'
fi
# Do not accept Git mirror mode or external receivepack overrides.
if git config --get-all remote.origin.mirror >/dev/null; then die 'mirror configuration prohibited'; fi
if git config --get-all remote.origin.receivepack >/dev/null; then die 'receivepack override prohibited'; fi
if git config --get-all remote.origin.vcs >/dev/null; then die 'remote helper override prohibited'; fi
verify_urls() {
  local description=$1 values=$2 url count=0
  [[ -n $values ]] || die "$description is empty"
  while IFS= read -r url; do
    [[ $url == "$ALLOWED_REMOTE" ]] || die "$description does not exactly match approved target"
    ((count+=1))
  done <<< "$values"
  [[ $count -eq 1 ]] || die "$description must contain exactly one URL"
}
verify_urls 'raw fetch URL' "$(git config --get-all remote.origin.url)"
if raw_push=$(git config --get-all remote.origin.pushurl); then
  verify_urls 'raw push URL' "$raw_push"
fi
verify_urls 'resolved fetch URL' "$(git remote get-url --all origin)"
verify_urls 'resolved push URL' "$(git remote get-url --push --all origin)"
sha=$(git rev-parse --verify "refs/heads/$branch^{commit}") || die "missing local branch $branch"
[[ $sha =~ ^[0-9a-f]{40}$ ]] || die 'expected a SHA-1 commit'
[[ -z $expected || $sha == "$expected" ]] || die 'local ref and expected candidate differ'
if [[ $mode == check ]]; then
  printf '[GIT GUARD CHECK PASS] %s %s\n' "$branch" "$sha"
  exit 0
fi
[[ ${KRITIKA_ALLOW_REMOTE_PUSH:-0} == 1 ]] || die 'KRITIKA_ALLOW_REMOTE_PUSH=1 required'
# Explicit source and destination, no force, no tag following, no HTTPS redirect.
git -c http.followRedirects=false -c push.followTags=false push --no-follow-tags --porcelain origin "$sha:refs/heads/$branch"
