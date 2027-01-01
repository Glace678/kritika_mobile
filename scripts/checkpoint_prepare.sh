#!/usr/bin/env bash
# Prepares a local recovery checkpoint, never implies Drive PASS.
set -euo pipefail
: "${WORK_ROOT:?source the approved local env.sh}"
: "${KRITIKA_REPO:?source the approved local env.sh}"
[[ $# -ge 1 ]] || { echo "usage: $0 --partial | --full <approved-main-sha>" >&2; exit 64; }
case "$1" in
  --partial) [[ $# == 1 ]] || exit 64;;
  --full) [[ $# == 2 && $2 =~ ^[0-9a-f]{40}$ ]] || exit 64;;
  *) exit 64;;
esac
d="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
mkdir -p "$WORK_ROOT/audit_receipts/snapshots"
exec 9>"$WORK_ROOT/audit_receipts/.checkpoint.lock"
flock -n 9 || { echo 'another checkpoint in progress' >&2; exit 69; }
"$d/disk_guard.sh" "$WORK_ROOT" --cleanup >&2
cd "$KRITIKA_REPO"
"$d/guard_git_remote.sh" --check-only main >&2
branches=(main feat/s1-base-net-data-lua feat/s2-combat-world-sim feat/s3-rhi-vfx-assets feat/s4-audio-ui-apk)
git_status=NOT_RUN_PARTIAL
if [[ $1 == --full ]]; then
  [[ $(git rev-parse refs/heads/main) == "$2" ]] || { echo 'main review SHA mismatch' >&2; exit 66; }
  [[ -z $(git status --porcelain --untracked-files=all) ]] || { echo 'main must be clean' >&2; exit 66; }
  declare -A shas
  for b in "${branches[@]}"; do
    "$d/guard_git_remote.sh" --check-only "$b" >&2
    shas[$b]="$(git rev-parse --verify "refs/heads/$b")"
  done
  git_status=PASS
  for b in "${branches[@]}"; do
    if ! "$d/push_and_verify.sh" "$b" "${shas[$b]}" >&2; then git_status=BLOCKED_OR_PARTIAL; break; fi
  done
fi
# Always prepare a local bundle even if a verified-scope push fails.
receipt="$("$d/create_snapshot.sh" --repo "$KRITIKA_REPO" --output "$WORK_ROOT/audit_receipts/snapshots")"
python3 - "$git_status" "$receipt" <<'PY'
import json,sys
r=json.loads(sys.argv[2])
r["checkpoint_git_push_status"]=sys.argv[1]
r["drive_readback"]="PENDING"
r["dual_backup_status"]="PENDING" if sys.argv[1]=="PASS" else "BLOCKED_OR_PARTIAL"
print(json.dumps(r,indent=2))
PY
