#!/usr/bin/env python3
"""Fail-closed, read-only audit of a paused agent's exact candidate commit.

Audits both the complete post-merge-base commit history and the aggregate tree
change. All changed symlinks/gitlinks are conservatively prohibited; ignored
untracked files must also be removed before auditing. The caller must pause the
agent and separately enforce a guarded push; this check does not acquire a lock.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
from dataclasses import dataclass


BRANCH = {
    "s1": "feat/s1-base-net-data-lua",
    "s2": "feat/s2-combat-world-sim",
    "s3": "feat/s3-rhi-vfx-assets",
    "s4": "feat/s4-audio-ui-apk",
}

DIRECTORIES = {
    "s1": ("core/base", "core/net", "core/data", "core/script",
           "third_party/lua51", "third_party/sqlite3", "third_party/lz4", "third_party/lzma",
           "tests/unit/base", "tests/unit/net", "tests/unit/data", "tests/unit/script",
           "tests/integration/fairplay_harness"),
    "s2": ("core/combat", "core/world", "tools/offline_sim",
           "tests/unit/combat", "tests/unit/world"),
    "s3": ("core/gfx", "core/vfx", "shaders_mobile", "assets_meta",
           "tools/mobile_asset_prep", "shells/linux_headless",
           "tests/unit/gfx", "tests/unit/vfx", "tests/visual"),
    "s4": ("core/audio", "core/ui", "shells/android", "tests/unit/audio", "tests/unit/ui"),
}

EXACT_FILES = {
    "s1": ("tools/gen_protocol_cpp20.py", "tools/gen_sdb_cpp20.py", "tools/xml_to_kmdb.py",
           "tools/split_lua_bundle.py", "tools/scan_lua_host_api.py"),
    "s2": (),
    "s3": ("tools/vfx_compiler.py", "tools/validate_shaders.py"),
    "s4": (),
}

# Wildcard is confined to one path component, followed optionally by descendants.
COMPONENT_PREFIXES = {
    "s1": (("tests/integration", "live_server_e2e"),),
    "s2": (),
    "s3": (("tests/perf", "vfx"),),
    "s4": (),
}

SHA = re.compile(r"^[0-9a-f]{40}$")
RAW_CHANGE = re.compile(
    rb"^:(000000|100644|100755|120000|160000) "
    rb"(000000|100644|100755|120000|160000) [0-9a-f]{40} [0-9a-f]{40} "
    rb"([AMDT]|[RC][0-9]{1,3})$"
)
UNSAFE_MODES = {b"120000", b"160000"}


class FenceFailure(RuntimeError):
    pass


def git_env() -> dict[str, str]:
    env = os.environ.copy()
    for key in tuple(env):
        if key.startswith("GIT_CONFIG") or key in {
            "GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE",
            "GIT_OBJECT_DIRECTORY", "GIT_ALTERNATE_OBJECT_DIRECTORIES",
            "GIT_NAMESPACE", "GIT_REPLACE_REF_BASE", "GIT_SHALLOW_FILE",
            "GIT_EXTERNAL_DIFF", "GIT_DIFF_OPTS",
        }:
            env.pop(key, None)
    env.update({
        "GIT_CONFIG_NOSYSTEM": "1",
        "GIT_CONFIG_GLOBAL": os.devnull,
        "GIT_NO_REPLACE_OBJECTS": "1",
        "GIT_OPTIONAL_LOCKS": "0",
        "LC_ALL": "C",
    })
    return env


class Git:
    def __init__(self, worktree: Path):
        self.worktree = worktree
        self.env = git_env()

    def call(self, *args: str, allow_one: bool = False) -> subprocess.CompletedProcess[bytes]:
        # Disable worktree fsmonitor: a stale monitor cannot mask ordinary edits.
        cmd = ["git", "-C", str(self.worktree), "-c", "core.fsmonitor=false",
               "-c", "core.ignoreStat=false", "-c", "diff.renameLimit=0", *args]
        try:
            result = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                    check=False, env=self.env, timeout=120)
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise FenceFailure(f"git invocation failed: {args!r}: {exc}") from exc
        if result.returncode != 0 and not (allow_one and result.returncode == 1):
            raise FenceFailure(f"git {args!r} failed ({result.returncode}): {result.stderr[:2048]!r}")
        return result

    def bytes(self, *args: str) -> bytes:
        return self.call(*args).stdout

    def text(self, *args: str) -> str:
        return self.bytes(*args).decode("utf-8", errors="strict").rstrip("\n")

    def ancestor(self, a: str, b: str) -> bool:
        return self.call("merge-base", "--is-ancestor", a, b, allow_one=True).returncode == 0

    def commit(self, revision: str) -> str:
        output = self.text("rev-parse", "--verify", f"{revision}^{{commit}}")
        if not SHA.fullmatch(output):
            raise FenceFailure(f"non-SHA1 commit identifier: {output!r}")
        return output


@dataclass(frozen=True)
class Change:
    old_mode: bytes
    new_mode: bytes
    status: bytes
    paths: tuple[bytes, ...]


def parse_changes(raw: bytes) -> list[Change]:
    if not raw:
        return []
    if not raw.endswith(b"\0"):
        raise FenceFailure("unterminated raw git diff")
    records = raw[:-1].split(b"\0")
    changes = []
    i = 0
    while i < len(records):
        head = RAW_CHANGE.fullmatch(records[i])
        if not head:
            raise FenceFailure(f"unexpected raw git diff header: {records[i]!r}")
        old_mode, new_mode, status = head.groups()
        count = 2 if status.startswith((b"R", b"C")) else 1
        if i + count >= len(records):
            raise FenceFailure("truncated raw git diff path records")
        paths = tuple(records[i + 1:i + count + 1])
        if not all(paths):
            raise FenceFailure("empty raw git diff path")
        changes.append(Change(old_mode, new_mode, status, paths))
        i += count + 1
    return changes


def owned(agent: str, path: bytes) -> bool:
    # Git's slash-separated UTF-8 paths; reject ambiguous separators/control bytes.
    try:
        p = path.decode("utf-8", errors="strict")
    except UnicodeDecodeError:
        return False
    parts = p.split("/")
    if any(part in ("", ".", "..") for part in parts):
        return False
    if "\\" in p or any(ord(c) < 32 or ord(c) == 127 for c in p):
        return False
    if any(part.casefold() == ".git" for part in parts):
        return False
    dirs = (*DIRECTORIES[agent], f"docs/agent_specs/{agent}", f"docs/evidence_wave05/{agent}",
            f"artifacts/staging/{agent}")
    if any(p.startswith(folder + "/") for folder in dirs) or p in EXACT_FILES[agent]:
        return True
    for directory, prefix in COMPONENT_PREFIXES[agent]:
        if p.startswith(directory + "/"):
            component = p[len(directory) + 1:].split("/", 1)[0]
            if component.startswith(prefix):
                return True
    return False


def audit_delta(git: Git, agent: str, before: str, after: str, context: str) -> int:
    # -C with --find-copies-harder includes unchanged source files in copy detection.
    # -l0 prevents Git's rename limit from silently weakening move/copy coverage.
    raw = git.bytes("diff-tree", "-r", "--raw", "-z", "--no-commit-id", "--no-abbrev",
                    "-M", "-C", "--find-copies-harder", "-l0", "--no-ext-diff", "--no-textconv",
                    before, after, "--")
    changes = parse_changes(raw)
    for change in changes:
        for path in change.paths:
            if not owned(agent, path):
                raise FenceFailure(f"{context}: out-of-scope path {path!r} ({change.status!r})")
        if change.old_mode in UNSAFE_MODES or change.new_mode in UNSAFE_MODES:
            raise FenceFailure(f"{context}: symlink/gitlink modification prohibited {change.paths!r}")
    return len(changes)


def assert_clean(git: Git) -> None:
    # Explicitly include ignored files and submodule changes, not merely standard git status.
    status = git.bytes("status", "--porcelain=v1", "-z", "--untracked-files=all",
                       "--ignored=matching", "--ignore-submodules=none")
    if status:
        raise FenceFailure(f"dirty/untracked worktree (including ignored files): {status[:2048]!r}")
    # Skip-worktree or assume-unchanged can mask edits from Git's ordinary status.
    flags = git.bytes("ls-files", "-v", "-z").split(b"\0")
    for entry in flags:
        if entry and (entry[:1] == b"S" or b"a" <= entry[:1] <= b"z"):
            raise FenceFailure(f"masked index entry (skip-worktree/assume-unchanged): {entry[:2048]!r}")


def audit(agent: str, worktree: Path, base: str, candidate: str) -> str:
    if not SHA.fullmatch(candidate):
        raise FenceFailure("--candidate must be a full 40-character lowercase hexadecimal commit SHA")
    if base != "main":
        raise FenceFailure("--base must be the main branch")
    path = worktree.resolve(strict=True)
    git = Git(path)
    if git.text("rev-parse", "--is-inside-work-tree") != "true":
        raise FenceFailure("not inside a Git working tree")
    actual_top = Path(git.text("rev-parse", "--show-toplevel")).resolve(strict=True)
    if actual_top != path:
        raise FenceFailure(f"--worktree must name the root, got {path!s}, expected {actual_top!s}")
    if git.text("rev-parse", "--is-shallow-repository") != "false":
        raise FenceFailure("shallow history is not an auditable candidate")
    branch_ref = f"refs/heads/{BRANCH[agent]}"
    if git.text("symbolic-ref", "HEAD") != branch_ref:
        raise FenceFailure(f"agent must be on {branch_ref}")
    if git.commit("HEAD") != candidate or git.commit(branch_ref) != candidate:
        raise FenceFailure("candidate does not equal worktree HEAD and agent branch tip")
    base_sha = git.commit("refs/heads/main")
    merge_bases = git.text("merge-base", "--all", base_sha, candidate).splitlines()
    if len(merge_bases) != 1 or not SHA.fullmatch(merge_bases[0]):
        raise FenceFailure("expected one unambiguous merge base")
    merge_base = merge_bases[0]
    assert_clean(git)

    # Audit every post-base commit. For a merge syncing main, compare against its
    # main-parent (which prevents attribution of legitimate main-only changes
    # to the agent). For other merges, audit against every parent. The ancestry
    # traversal independently audits any non-base commits brought in by a merge.
    commits = git.text("rev-list", "--reverse", "--topo-order", f"{merge_base}..{candidate}").splitlines()
    total_changes = 0
    for commit in commits:
        if not SHA.fullmatch(commit):
            raise FenceFailure("unexpected history identifier")
        parts = git.text("rev-list", "--parents", "-n", "1", commit).split()
        if not parts or parts[0] != commit or len(parts) < 2 or not all(SHA.fullmatch(p) for p in parts):
            raise FenceFailure(f"invalid parent information for {commit}")
        parents = parts[1:]
        main_parents = [parent for parent in parents if git.ancestor(parent, base_sha)]
        if len(main_parents) > 1:
            # Multiple main ancestors are tolerated only if all form a chain;
            # compare against the latest, never an incomparable parent.
            maximal = [p for p in main_parents if not any(p != q and git.ancestor(p, q) for q in main_parents)]
            if len(maximal) != 1:
                raise FenceFailure(f"ambiguous main-parent merge for {commit}")
            main_parents = maximal
        for parent in (main_parents if main_parents else parents):
            total_changes += audit_delta(git, agent, parent, commit, f"commit {commit}")

    net_changes = audit_delta(git, agent, merge_base, candidate, "merge-base net diff")
    # Detect concurrent tip/base/status changes. A paused producer is still mandatory.
    if git.commit("HEAD") != candidate or git.commit(branch_ref) != candidate:
        raise FenceFailure("agent tip moved during audit")
    if git.text("symbolic-ref", "HEAD") != branch_ref or git.commit("refs/heads/main") != base_sha:
        raise FenceFailure("agent branch or main moved during audit")
    assert_clean(git)
    return (f"PASS agent={agent} candidate={candidate} base={base_sha} merge_base={merge_base} "
            f"commits={len(commits)} historical_changes={total_changes} net_changes={net_changes}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--agent", required=True, choices=sorted(BRANCH))
    parser.add_argument("--worktree", required=True, type=Path)
    parser.add_argument("--base", required=True)
    parser.add_argument("--candidate", required=True)
    args = parser.parse_args()
    try:
        print(audit(args.agent, args.worktree, args.base, args.candidate))
        return 0
    except (FenceFailure, OSError, UnicodeError) as exc:
        print(f"FAIL worktree fence: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
