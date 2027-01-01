#!/usr/bin/env bash
# Only an explicitly disposable project-owned cache subtree can be cleaned.
set -euo pipefail
[[ $# -ge 1 && $# -le 2 ]] || { echo "usage: disk_guard.sh <WORK_ROOT> [--cleanup]" >&2; exit 64; }
[[ $# -eq 1 || $2 == --cleanup ]] || exit 64
exec python3 "$(dirname -- "${BASH_SOURCE[0]}")/disk_guard.py" "$@"
