#!/usr/bin/env python3
"""Local-only fixture tests; never touch a remote or an actual project worktree."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

FENCE = Path(__file__).resolve().parents[2] / "tools" / "check_worktree_fence.py"
PYTHON = os.environ.get("PYTHON", "python3")


class FenceTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="fence-tests-")
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.main = self.root / "main"
        self.wt = self.root / "agent"
        self.main.mkdir()
        self.git(self.main, "init", "-b", "main")
        self.git(self.main, "config", "user.name", "Local Test")
        self.git(self.main, "config", "user.email", "test@example.invalid")
        self.git(self.main, "config", "commit.gpgsign", "false")
        self.write(self.main, "CMakeLists.txt", "commander ownership\n")
        self.write(self.main, ".gitignore", "ignored.cache\n")
        self.write(self.main, "core/base/original.cpp", "old s1 content\n")
        self.write(self.main, "docs/private.txt", "unique commander private content\n")
        self.write(self.main, "core/world/original.cpp", "old s2 content\n")
        self.commit(self.main, "base")
        self.git(self.main, "worktree", "add", "-b", "feat/s1-base-net-data-lua", str(self.wt), "main")

    def git(self, cwd, *args):
        result = subprocess.run(["git", "-C", str(cwd), *args],
                                capture_output=True, text=True, check=True)
        return result.stdout.strip()

    def write(self, cwd, path, content):
        target = cwd / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(content)

    def commit(self, cwd, message):
        self.git(cwd, "add", "-A")
        self.git(cwd, "commit", "-m", message)
        return self.git(cwd, "rev-parse", "HEAD")

    def run_fence(self, sha=None, agent="s1", worktree=None, base="main"):
        if sha is None:
            sha = self.git(self.wt, "rev-parse", "HEAD")
        process = subprocess.run([PYTHON, str(FENCE), "--agent", agent, "--worktree",
                                  str(worktree or self.wt), "--base", base, "--candidate", sha],
                                 capture_output=True, text=True)
        return process.returncode, process.stdout + process.stderr

    def assert_pass(self, **kwargs):
        code, message = self.run_fence(**kwargs)
        self.assertEqual(code, 0, message)
        self.assertIn("PASS", message)

    def assert_fail(self, substring, **kwargs):
        code, message = self.run_fence(**kwargs)
        self.assertNotEqual(code, 0, message)
        self.assertIn(substring, message)

    def test_allowed_owned_and_wildcard(self):
        self.write(self.wt, "core/base/new file.cpp", "int fresh;\n")
        self.write(self.wt, "tools/gen_protocol_cpp20.py", "# original utility\n")
        self.write(self.wt, "tests/integration/live_server_e2e_example/test.cpp", "int test;\n")
        self.write(self.wt, "artifacts/staging/s1/receipt.json", "{}\n")
        self.commit(self.wt, "allowed")
        self.assert_pass()

    def test_wrong_component(self):
        self.write(self.wt, "core/baseevil/no.cpp", "int invalid;\n")
        self.commit(self.wt, "prefix collision")
        self.assert_fail("out-of-scope")

    def test_agent_cross_ownership(self):
        self.write(self.wt, "core/world/original.cpp", "unauthorized\n")
        self.commit(self.wt, "out of scope")
        self.assert_fail("out-of-scope")

    def test_history_concealment(self):
        self.write(self.wt, "CMakeLists.txt", "unauthorized edit\n")
        self.commit(self.wt, "forbidden prior commit")
        self.write(self.wt, "CMakeLists.txt", "commander ownership\n")
        self.commit(self.wt, "hide forbidden edit")
        self.write(self.wt, "core/base/legitimate.cpp", "int data;\n")
        self.commit(self.wt, "clean net change")
        self.assert_fail("out-of-scope")

    def test_rename_crossing_old_path(self):
        self.git(self.wt, "mv", "docs/private.txt", "core/base/stolen.txt")
        self.commit(self.wt, "rename")
        self.assert_fail("out-of-scope")

    def test_copy_crossing_unchanged_old_path(self):
        self.write(self.wt, "core/base/stolen.txt", (self.wt / "docs/private.txt").read_text())
        self.commit(self.wt, "copy")
        self.assert_fail("out-of-scope")

    def test_owned_rename(self):
        self.git(self.wt, "mv", "core/base/original.cpp", "core/base/renamed.cpp")
        self.commit(self.wt, "allowed rename")
        self.assert_pass()

    def test_dirty_tracked(self):
        self.write(self.wt, "core/base/original.cpp", "dirty\n")
        self.assert_fail("dirty/untracked")

    def test_dirty_staged(self):
        self.write(self.wt, "core/base/original.cpp", "staged\n")
        self.git(self.wt, "add", "core/base/original.cpp")
        self.assert_fail("dirty/untracked")

    def test_untracked(self):
        self.write(self.wt, "core/base/untracked.cpp", "untracked\n")
        self.assert_fail("dirty/untracked")

    def test_ignored_untracked(self):
        self.write(self.wt, "ignored.cache", "hidden\n")
        self.assert_fail("dirty/untracked")

    def test_symlink(self):
        (self.wt / "core/base/escape").symlink_to("../../docs/private.txt")
        self.commit(self.wt, "symlink")
        self.assert_fail("symlink/gitlink")

    def test_internal_symlink_also_rejected(self):
        (self.wt / "core/base/alias").symlink_to("original.cpp")
        self.commit(self.wt, "internal symlink")
        self.assert_fail("symlink/gitlink")

    def test_gitlink(self):
        sha = self.git(self.wt, "rev-parse", "HEAD")
        self.git(self.wt, "update-index", "--add", "--cacheinfo", "160000," + sha + ",core/base/link")
        self.git(self.wt, "commit", "-m", "gitlink")
        # Remove before the candidate, making the worktree clean and net delta empty.
        # Only full history plus raw-mode inspection can detect the illicit gitlink.
        self.git(self.wt, "update-index", "--force-remove", "core/base/link")
        self.git(self.wt, "commit", "-m", "hide gitlink")
        self.assert_fail("symlink/gitlink")

    def test_exact_sha_and_branch(self):
        sha = self.git(self.wt, "rev-parse", "HEAD")
        self.assert_fail("full 40-character", sha=sha[:12])
        self.assert_fail("agent must be on", agent="s2")
        self.write(self.wt, "core/base/new.cpp", "int x;\n")
        self.commit(self.wt, "move tip")
        self.assert_fail("does not equal", sha=sha)

    def test_main_only_addition_and_merge(self):
        self.write(self.wt, "core/base/agent.cpp", "int branch_work;\n")
        self.commit(self.wt, "agent")
        self.write(self.main, "docs/commander-new.txt", "main only\n")
        self.commit(self.main, "main only")
        self.assert_pass()  # unrelated main addition not charged to the agent.
        self.git(self.wt, "merge", "--no-ff", "-m", "sync main", "main")
        self.assert_pass()  # legitimate main merge doesn't inherit wrong ownership.

    def test_skip_worktree_flag(self):
        self.git(self.wt, "update-index", "--skip-worktree", "core/base/original.cpp")
        self.assert_fail("masked index entry")

    def test_assume_unchanged_flag(self):
        self.git(self.wt, "update-index", "--assume-unchanged", "core/base/original.cpp")
        self.assert_fail("masked index entry")

    def test_other_agent_matrices(self):
        cases = (
            ("s2", "feat/s2-combat-world-sim", "tools/offline_sim/generic.cpp"),
            ("s3", "feat/s3-rhi-vfx-assets", "tests/perf/vfx_fixture/check.cpp"),
            ("s4", "feat/s4-audio-ui-apk", "shells/android/generic.cpp"),
        )
        for agent, branch, allowed in cases:
            wt = self.root / agent
            self.git(self.main, "worktree", "add", "-b", branch, str(wt), "main")
            self.write(wt, allowed, "int generic;\n")
            sha = self.commit(wt, "allowed path")
            self.assert_pass(sha=sha, agent=agent, worktree=wt)
            self.write(wt, "core/base/forbidden.cpp", "int forbidden;\n")
            sha = self.commit(wt, "agent cross-ownership")
            self.assert_fail("out-of-scope", sha=sha, agent=agent, worktree=wt)

    def test_invalid_root_and_base(self):
        self.assert_fail("must name the root", worktree=self.wt / "core" / "base")
        self.assert_fail("must be the main", base="HEAD")


if __name__ == "__main__":
    unittest.main(verbosity=2)
