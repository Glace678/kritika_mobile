#!/usr/bin/env python3
import argparse
import json
import os
from pathlib import Path
import stat
import time

GIB = 1024 ** 3
MIN_START_FREE = 10 * GIB

def metrics(root):
    s = os.statvfs(root)
    avail = s.f_bavail * s.f_frsize
    used = (s.f_blocks - s.f_bfree) * s.f_frsize
    percent = 100 * used / (used + avail) if used + avail else 100
    return {"free_bytes": avail, "used_percent": percent}

def gc_cache(root):
    # The caller can stage *finished, disposable* cache files here. The name is
    # intentionally not tmp, repositories, toolpool, inputs, or build artifacts.
    cache = root / ".env_cache" / "gc_eligible"
    removed = 0
    count = 0
    # Reject any symlink ancestor; never follow directory symlinks.
    for directory in (root / ".env_cache", cache):
        if directory.is_symlink():
            raise RuntimeError(f"unsafe cache path: {directory}")
    if not cache.exists():
        return count, removed
    cutoff = time.time() - 3600
    # Flat cache; a caller only places closed, regenerable files here after
    # compilation/download. Never recursively delete arbitrary subtrees.
    for item in cache.iterdir():
        inf = item.lstat()
        if stat.S_ISREG(inf.st_mode) and inf.st_uid == os.getuid() and inf.st_mtime <= cutoff:
            # A symlink substituted during the check is never followed by unlink.
            item.unlink()
            count += 1
            removed += inf.st_size
    return count, removed

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("root")
    ap.add_argument("--cleanup", action="store_true")
    args = ap.parse_args()
    requested = Path(args.root)
    if requested.is_symlink():
        raise RuntimeError("WORK_ROOT must not be a symlink")
    root = requested.resolve(strict=True)
    if root == Path("/") or not root.is_dir() or not os.access(root, os.W_OK):
        raise RuntimeError("invalid WORK_ROOT")
    before = metrics(root)
    count = freed = 0
    if args.cleanup and before["used_percent"] >= 80:
        count, freed = gc_cache(root)
    after = metrics(root)
    # 80% signals cleanup, 85% stops fresh jobs, 90% or <3 GiB hard-stops all
    # new disk-consuming actions. Nothing outside the GC subtree is deleted.
    if after["used_percent"] >= 90 or after["free_bytes"] < 3 * GIB: status, code = "HARD_STOP", 90
    elif after["used_percent"] >= 85 or after["free_bytes"] < 5 * GIB: status, code = "STOP_NEW", 85
    elif after["used_percent"] >= 80 or after["free_bytes"] < 8 * GIB: status, code = "WARN", 80
    else: status, code = "PASS", 0
    out = {"root": str(root), "before": before, "after": after,
           "startup_10_gib_met": after["free_bytes"] >= MIN_START_FREE,
           "cleanup": {"files": count, "bytes": freed}, "status": status}
    print(json.dumps(out, indent=2))
    return code

if __name__ == "__main__":
    raise SystemExit(main())
