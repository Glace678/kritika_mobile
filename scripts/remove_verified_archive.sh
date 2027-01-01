#!/usr/bin/env bash
# Invoke only AFTER successful extraction and validation of extracted content.
set -euo pipefail
[[ $# -eq 3 ]] || { echo 'usage: remove_verified_archive.sh <WORK_ROOT> <own-temp-archive> <sha256>' >&2; exit 64; }
python3 - "$@" <<'PY'
import hashlib
import os
from pathlib import Path
import re
import stat
import sys
root = Path(sys.argv[1]).resolve(strict=True)
candidate = Path(sys.argv[2])
sha = sys.argv[3]
if not re.fullmatch(r"[0-9a-f]{64}", sha):
    raise SystemExit("invalid expected SHA-256")
if candidate.is_symlink() or root == Path("/"):
    raise SystemExit("unsafe archive path")
path = candidate.resolve(strict=True)
allowed = [p for p in (root / "tmp", root / ".env_cache" / "tmp") if p.is_dir() and not p.is_symlink()]
if not any(path.is_relative_to(p) and path != p for p in allowed):
    raise SystemExit("archive outside project-owned temporary intake areas")
if not path.name.endswith((".tar.gz", ".tgz", ".tar.zst", ".zip", ".xz", ".tar.xz", ".gz", ".zst")):
    raise SystemExit("refusing unexpected archive extension")
s = path.lstat()
if not stat.S_ISREG(s.st_mode) or s.st_uid != os.getuid():
    raise SystemExit("not an owned regular file")
fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW)
try:
    with os.fdopen(fd, "rb") as f:
        a = os.fstat(f.fileno())
        if (a.st_dev, a.st_ino) != (s.st_dev, s.st_ino):
            raise SystemExit("archive changed before verification")
        h = hashlib.sha256()
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
        b = os.fstat(f.fileno())
    if h.hexdigest() != sha or (a.st_size, a.st_mtime_ns) != (b.st_size, b.st_mtime_ns):
        raise SystemExit("archive hash changed or mismatched; not deleted")
    c = path.lstat()
    if (c.st_dev, c.st_ino, c.st_size, c.st_mtime_ns) != (b.st_dev, b.st_ino, b.st_size, b.st_mtime_ns):
        raise SystemExit("archive path changed; not deleted")
    path.unlink()
    print(f"verified temporary archive removed: {path.name} {sha}")
except Exception:
    raise
PY
