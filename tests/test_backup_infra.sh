#!/usr/bin/env bash
# Local disposable repositories, never contact a network or send a real push.
set -euo pipefail
here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null
unset KRITIKA_ALLOW_REMOTE_PUSH
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
repo="$tmp/repo"
git init -q -b main "$repo"
git -C "$repo" config user.name 'local test'
git -C "$repo" config user.email 'test@example.invalid'
git -C "$repo" remote add origin https://github.com/Glace678/Kritika_Mobile.git
mkdir -p "$repo/docs" "$repo/artifacts"
printf '%s\n' 'bootstrap test' > "$repo/README.md"
printf '%s\n' 'test only' > "$repo/docs/status.md"
git -C "$repo" add .
git -C "$repo" commit -qm 'test fixture'
sha="$(git -C "$repo" rev-parse HEAD)"
guard="$here/scripts/guard_git_remote.sh"
push="$here/scripts/push_and_verify.sh"
check_ok() { (cd "$repo" && "$guard" --check-only main > /dev/null); }
must_fail() { if "$@" >/dev/null 2>&1; then printf 'expected failure: %s\n' "$*" >&2; exit 1; fi; }
reject() { must_fail bash -c 'cd "$1"; shift; "$@"' _ "$repo" "$@"; }
check_ok
# Missing local branch, wrong name, and no push authorization all fail pre-network.
reject "$guard" --check-only feat/s1-base-net-data-lua
reject "$guard" --check-only audit/ledger
reject "$guard" main
reject "$push" main 1111111111111111111111111111111111111111
reject "$push" main "$sha"
git -C "$repo" remote add other https://github.com/example/other.git
reject "$guard" --check-only main
git -C "$repo" remote remove other
git -C "$repo" config --add remote.origin.pushurl https://github.com/example/other.git
reject "$guard" --check-only main
git -C "$repo" config --unset-all remote.origin.pushurl
git -C "$repo" config --add remote.origin.url https://github.com/Glace678/Kritika_Mobile.git
reject "$guard" --check-only main
git -C "$repo" config --unset-all remote.origin.url
git -C "$repo" config remote.origin.url https://github.com/Glace678/Kritika_Mobile.git
git -C "$repo" config url.https://github.com/example/.insteadOf https://github.com/Glace678/
reject "$guard" --check-only main
git -C "$repo" config --unset url.https://github.com/example/.insteadOf
git -C "$repo" config url.https://github.com/example/.pushInsteadOf https://github.com/Glace678/
reject "$guard" --check-only main
git -C "$repo" config --unset url.https://github.com/example/.pushInsteadOf
git -C "$repo" config remote.origin.mirror true
reject "$guard" --check-only main
git -C "$repo" config --unset remote.origin.mirror
git -C "$repo" config remote.origin.vcs dangerous
reject "$guard" --check-only main
git -C "$repo" config --unset remote.origin.vcs
check_ok
git -C "$repo" worktree add -qb feat/s1-base-net-data-lua "$tmp/wt-s1" main
printf '%s\n' 'dirty main fixture' >> "$repo/README.md"
printf '%s\n' 'dirty worktree fixture' >> "$tmp/wt-s1/README.md"
printf '%s\n' 'artifact marker' > "$repo/artifacts/test.txt"
mkdir "$tmp/snaps"
"$here/scripts/create_snapshot.sh" --repo "$repo" --output "$tmp/snaps" > "$tmp/result.json"
archive="$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["path"])' "$tmp/result.json")"
zstd -tq "$archive"
(cd "$tmp/snaps" && sha256sum -c "$(basename "$archive").sha256")
mkdir "$tmp/extracted"
zstd -dc "$archive" | tar -C "$tmp/extracted" -xf -
git -C "$repo" bundle verify "$tmp/extracted/repo_all.bundle"
grep -q 'dirty main fixture' "$tmp/extracted/worktrees/main/diff.patch"
grep -q 'dirty worktree fixture' "$tmp/extracted/worktrees/feat__s1-base-net-data-lua/diff.patch"
grep -q 'artifact marker' "$tmp/extracted/artifacts/test.txt"
grep -q 'test only' "$tmp/extracted/docs/status.md"
python3 - "$tmp/extracted/snapshot_manifest.json" <<'PY'
import json,sys
r=json.load(open(sys.argv[1]))
assert not r['all_five_branches_present']
assert r['branch_shas']['feat/s2-combat-world-sim'] is None
assert r['worktrees']['main']['status']=='captured'
assert r['worktrees']['feat/s1-base-net-data-lua']['status']=='captured'
assert r['github_readback']==r['drive_readback']=='NOT_RUN'
PY
# Existing file collisions and file symlinks fail without damaging previous backup.
must_fail "$here/scripts/create_snapshot.sh" --repo "$repo" --output "$tmp/snaps"
mkdir "$tmp/symlink_snap"
ln -s /etc/passwd "$repo/artifacts/no"
must_fail "$here/scripts/create_snapshot.sh" --repo "$repo" --output "$tmp/symlink_snap"
rm "$repo/artifacts/no"
mkdir -p "$tmp/root/tmp" "$tmp/root/.env_cache/gc_eligible" "$tmp/root/repos"
printf dummy > "$tmp/root/tmp/test.zip"
hash="$(sha256sum "$tmp/root/tmp/test.zip" | cut -d' ' -f1)"
must_fail "$here/scripts/remove_verified_archive.sh" "$tmp/root" "$tmp/root/tmp/test.zip" "$(printf '%064d' 0)"
test -f "$tmp/root/tmp/test.zip"
cp "$tmp/root/tmp/test.zip" "$tmp/root/repos/forbidden.zip"
must_fail "$here/scripts/remove_verified_archive.sh" "$tmp/root" "$tmp/root/repos/forbidden.zip" "$hash"
test -f "$tmp/root/repos/forbidden.zip"
"$here/scripts/remove_verified_archive.sh" "$tmp/root" "$tmp/root/tmp/test.zip" "$hash"
test ! -e "$tmp/root/tmp/test.zip"
printf 'stale' > "$tmp/root/.env_cache/gc_eligible/stale"
printf 'fresh' > "$tmp/root/.env_cache/gc_eligible/fresh"
printf 'source' > "$tmp/root/repos/protected"
touch -d '2 hours ago' "$tmp/root/.env_cache/gc_eligible/stale"
touch -d '2 hours ago' "$tmp/root/repos/protected"
# Use direct function test to avoid forcing a real disk above 80%.
python3 - "$here" "$tmp/root" <<'PY'
import sys
from pathlib import Path
sys.path.insert(0,sys.argv[1]+'/scripts')
import disk_guard
root=Path(sys.argv[2])
count, bytes_removed=disk_guard.gc_cache(root)
assert count==1 and bytes_removed==5
assert not(root/'.env_cache/gc_eligible/stale').exists()
assert(root/'.env_cache/gc_eligible/fresh').exists()
assert(root/'repos/protected').exists()
PY
"$here/scripts/disk_guard.sh" "$tmp/root" --cleanup > "$tmp/disk.json" || code=$?
python3 - "$tmp/disk.json" <<'PY'
import json,sys
r=json.load(open(sys.argv[1]))
assert r['status'] in {'PASS','WARN','STOP_NEW','HARD_STOP'}
assert r['after']['free_bytes']>=0
PY
printf '%s\n' '[PASS] backup guard and snapshot fixture tests (offline; no push performed)'
