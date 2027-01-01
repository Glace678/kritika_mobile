#!/usr/bin/env python3
"""Build an atomic, verified recovery snapshot of an authorized Git repository.

No network operation. Missing worktrees/branches are explicit. Untracked source
contents outside docs/artifacts are not copied; their paths are in status.bin.
"""
import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

BRANCHES = ["main", "feat/s1-base-net-data-lua", "feat/s2-combat-world-sim",
            "feat/s3-rhi-vfx-assets", "feat/s4-audio-ui-apk"]

def run(args, *, cwd=None, check=True, **kw):
    return subprocess.run(args, cwd=cwd, check=check, **kw)

def git(repo, *args, check=True):
    return run(["git", "-C", str(repo), *args], check=check,
               stdout=subprocess.PIPE, stderr=subprocess.PIPE)

def clean_text(value):
    return value.decode("utf-8", "surrogateescape").strip()

def copy_regular_tree(src, dest):
    # Never dereference a symlink or copy special devices. Fail closed.
    if src.is_symlink() or not src.is_dir():
        raise ValueError(f"not a real directory: {src}")
    dest.mkdir(parents=True, exist_ok=False)
    for child in src.iterdir():
        mode = child.lstat().st_mode
        if stat.S_ISDIR(mode):
            copy_regular_tree(child, dest / child.name)
        elif stat.S_ISREG(mode):
            shutil.copy2(child, dest / child.name, follow_symlinks=False)
        else:
            raise ValueError(f"non-regular archive member rejected: {child}")

def parse_worktrees(raw):
    result = []
    current = {}
    for part in raw.split(b"\0"):
        if not part:
            if current:
                result.append(current)
                current = {}
            continue
        key, sep, value = part.partition(b" ")
        current[key.decode("ascii")] = os.fsdecode(value) if sep else True
    if current:
        result.append(current)
    return result

def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for data in iter(lambda: f.read(1024 * 1024), b""):
            h.update(data)
    return h.hexdigest()

def make_snapshot(repo, output):
    repo = Path(repo).resolve(strict=True)
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    guard = Path(__file__).resolve().with_name("guard_git_remote.sh")
    run([str(guard), "--check-only", "main"], cwd=repo, stdout=subprocess.DEVNULL)
    branch_shas = {}
    for branch in BRANCHES:
        ref = git(repo, "rev-parse", "--verify", f"refs/heads/{branch}^{{commit}}", check=False)
        sha = clean_text(ref.stdout) if ref.returncode == 0 else None
        if sha is not None and (len(sha) != 40 or any(c not in "0123456789abcdef" for c in sha)):
            raise RuntimeError(f"invalid SHA: {branch}")
        branch_shas[branch] = sha
    timestamp = dt.datetime.now(dt.timezone.utc)
    name = f"kritika_mobile_snap_{timestamp:%Y%m%d_%H%M}_{branch_shas['main'][:12]}.tar.zst"
    final = output / name
    meta_path = output / (name + ".sha256")
    if final.exists() or meta_path.exists():
        raise FileExistsError(f"snapshot collision: {name}; refusing overwrite")
    with tempfile.TemporaryDirectory(prefix=".snapshot-", dir=output) as tmp:
        tmp = Path(tmp)
        stage = tmp / "payload"
        stage.mkdir()
        bundle = stage / "repo_all.bundle"
        git(repo, "bundle", "create", str(bundle), "--all")
        git(repo, "bundle", "verify", str(bundle))
        trees = parse_worktrees(git(repo, "worktree", "list", "--porcelain", "-z").stdout)
        receipts = {}
        for wt in trees:
            ref = wt.get("branch", "")
            if not isinstance(ref, str) or not ref.startswith("refs/heads/"):
                continue
            branch = ref.removeprefix("refs/heads/")
            if branch not in BRANCHES:
                continue
            path = Path(wt["worktree"])
            slot = stage / "worktrees" / branch.replace("/", "__")
            slot.mkdir(parents=True)
            if not path.is_dir():
                receipts[branch] = {"path": str(path), "status": "unavailable"}
                continue
            head = clean_text(git(path, "rev-parse", "HEAD").stdout)
            if head != branch_shas[branch]:
                raise RuntimeError(f"worktree changed during snapshot: {branch}")
            patch = git(path, "diff", "--binary", "--no-ext-diff", "HEAD", "--").stdout
            status = git(path, "status", "--porcelain=v1", "-z", "--untracked-files=all").stdout
            (slot / "diff.patch").write_bytes(patch)
            (slot / "status.bin").write_bytes(status)
            receipts[branch] = {"path": str(path), "status": "captured", "head": head,
                                "diff_bytes": len(patch), "status_bytes": len(status)}
        copied = []
        for name_part in ("docs", "artifacts"):
            source = repo / name_part
            if source.exists() or source.is_symlink():
                copy_regular_tree(source, stage / name_part)
                copied.append(name_part)
        # Check references were stable across capture. Status/diff writers must be
        # quiescent; caller is responsible for the worktree intake barrier.
        for branch, before in branch_shas.items():
            r = git(repo, "rev-parse", "--verify", f"refs/heads/{branch}^{{commit}}", check=False)
            after = clean_text(r.stdout) if r.returncode == 0 else None
            if before != after:
                raise RuntimeError(f"branch changed during snapshot: {branch}")
        manifest = {"schema_version": 1, "created_at": timestamp.isoformat(),
                    "main_sha": branch_shas["main"], "branch_shas": branch_shas,
                    "all_five_branches_present": all(branch_shas.values()),
                    "worktrees": receipts, "copied_trees": copied,
                    "untracked_contents_outside_docs_artifacts": "not_captured",
                    "bundle_sha256": digest(bundle),
                    "github_readback": "NOT_RUN", "drive_readback": "NOT_RUN"}
        (stage / "snapshot_manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=True) + "\n")
        archive = tmp / name
        # tar -cf - and zstd stream without an intermediate uncompressed archive.
        with archive.open("xb") as out:
            p1 = subprocess.Popen(["tar", "-C", str(stage), "-cf", "-", "."], stdout=subprocess.PIPE)
            assert p1.stdout is not None
            p2 = subprocess.Popen(["zstd", "-T1", "-5", "-q", "-c"], stdin=p1.stdout, stdout=out)
            p1.stdout.close()
            rc2, rc1 = p2.wait(), p1.wait()
            if rc1 or rc2:
                raise RuntimeError(f"archive pipeline failed: tar={rc1}, zstd={rc2}")
        run(["zstd", "-q", "-t", str(archive)])
        # Atomic hard links refuse an existing checkpoint and avoid partial files.
        sh = digest(archive)
        summary = f"{sh}  {final.name}\n"
        tmp_hash = tmp / (name + ".sha256")
        tmp_hash.write_text(summary)
        os.link(archive, final)
        try:
            os.link(tmp_hash, meta_path)
        except BaseException:
            final.unlink()
            raise
    return {"path": str(final), "bytes": final.stat().st_size, "sha256": sh,
            "manifest": manifest}

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", required=True)
    ap.add_argument("--output", required=True)
    args = ap.parse_args()
    print(json.dumps(make_snapshot(args.repo, args.output), indent=2, ensure_ascii=True))
