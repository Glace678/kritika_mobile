# Resume — Wave 0 partial checkpoint

1. Restore this repository from the verified partial Drive bundle if local work root is absent.
2. `source /workspace/kritika_work/env.sh` when available; recreate with `python3 tools/init_work_root.py --work-root /workspace/kritika_work` (10 GiB free, 80% GC, conservative 2 total jobs, 1 per compile/link).
3. Inspect `docs/TOOL_LOCK.json` and `docs/BLOCKER_CIRCUIT_BREAKER.md`. Provision trusted missing
   CMake/Ninja and Android tools; rerun the tool lock. Git CLI must be securely authorized.
4. Run `scripts/verify_host_foundation.sh` for original FrameArena and ByteCursor release / ASan+UBSan tests.
5. Run `tests/test_backup_infra.sh` and `python3 tests/tools/test_worktree_fence.py`; verify guard and perform regular fast-forward write only
   against the authorized repository. Complete real five-ref readback only once all approved refs exist.
6. A partial local backup can be regenerated via `scripts/checkpoint_prepare.sh --partial`; full mode requires approved SHA, all five refs and a separately verified Drive upload.
7. Check `docs/WAVE05_APPROVAL.json`. No contract freeze or actual developmental worktrees yet.
   Review an original-engine API design and approve it before phase transition.
8. Drive lock: https://drive.google.com/drive/folders/1vxafwrIePOVLSFCK04clvKIGCuEEcdxy.

Remote main readback before checkpoint: `16323e8ea56ebdc247b86b763c614c72199ab24e`.
Server read-only main: `c76e293b7c4418ee9f28afb345869eede2877633`.
Input manifest SHA: `2cdad8b7aef0d29e7d6b72e2e396b3dbc6b2193372f358aa5b47a4f652143ca0`.
