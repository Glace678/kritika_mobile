# Native C++20 action-engine foundation

Original engine infrastructure with Android-oriented contracts and Linux host verification.
This checkout is a partial Wave 0 checkpoint, not an Android game build, a third-party
game recreation, or a claim of original-game fidelity. No external game assets are distributed.

## Quick local verification

From a writable local development volume with at least 10 GiB free:

```bash
python3 tools/init_work_root.py --work-root /workspace/kritika_work
source /workspace/kritika_work/env.sh
scripts/verify_host_foundation.sh
tests/test_backup_infra.sh
python3 tests/tools/test_worktree_fence.py
```

See `docs/RESUME_HERE.md` for the actual checkpoint and `docs/GLOBAL_STATE.json` for
unverified gates and blockers. The CLI remote guard permits only the explicitly authorized
repository and five scoped branches. Never place credentials or raw inputs in this repository.
