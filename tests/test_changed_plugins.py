"""Tests for scripts/changed_plugins.py.

    python3 -m unittest discover -s tests
"""
import os
import pathlib
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import changed_plugins as cp  # noqa: E402


class ChangedPluginsTest(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = pathlib.Path(self.tmp.name)
        self.saved_cwd = os.getcwd()
        os.chdir(self.repo)
        self._git("init", "-q", "-b", "main")
        self._git("config", "user.name", "Test")
        self._git("config", "user.email", "test@example.invalid")
        self._write("themes/aurora/manifest.json", "{}")
        self._write("themes/aurora/theme.json", "{}")
        self._write("apps/snake/manifest.json", "{}")
        self._write("apps/snake/build.sh", "#!/bin/sh\n")
        self._write("apps/doom/manifest.json", "{}")
        self._write("apps/doom/build.sh", "#!/bin/sh\n")
        self._write("sdk/hng_app.h", "//\n")
        self._write("scripts/build_repository.py", "#\n")
        self._write("README.md", "hi\n")
        self._write("repository.json", "{}\n")
        self._git("add", ".")
        self._git("commit", "-q", "-m", "init")
        self.base = self._git("rev-parse", "HEAD").strip()

    def tearDown(self) -> None:
        os.chdir(self.saved_cwd)
        self.tmp.cleanup()

    def _git(self, *args: str) -> str:
        return subprocess.run(["git", *args], check=True, stdout=subprocess.PIPE, text=True).stdout

    def _write(self, rel: str, content: str) -> None:
        p = self.repo / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(content, encoding="utf-8")

    def _commit(self, rel: str, content: str, msg: str = "change") -> None:
        self._write(rel, content)
        self._git("add", rel)
        self._git("commit", "-q", "-m", msg)

    def test_single_theme(self) -> None:
        self._commit("themes/aurora/theme.json", '{"a": 1}')
        picked, apps, code = cp.select(self.base)
        self.assertEqual(picked, {"aurora"})
        self.assertEqual(apps, set())
        self.assertTrue(code)

    def test_single_app(self) -> None:
        self._commit("apps/snake/src/snake.c", "int main() {}\n")
        picked, apps, code = cp.select(self.base)
        self.assertEqual(picked, {"snake"})
        self.assertEqual(apps, {"snake"})
        self.assertTrue(code)

    def test_theme_and_app(self) -> None:
        self._write("themes/aurora/theme.json", '{"a": 1}')
        self._write("apps/doom/src/doom.c", "//\n")
        self._git("add", ".")
        self._git("commit", "-q", "-m", "both")
        picked, apps, code = cp.select(self.base)
        self.assertEqual(picked, {"aurora", "doom"})
        self.assertEqual(apps, {"doom"})
        self.assertTrue(code)

    def test_docs_and_repository_json_only_skip(self) -> None:
        self._write("README.md", "updated\n")
        self._write("apps/doom/README.md", "docs\n")
        self._write("repository.json", '{"v": 1}\n')
        self._git("add", ".")
        self._git("commit", "-q", "-m", "docs")
        picked, apps, code = cp.select(self.base)
        self.assertEqual(picked, set())
        self.assertEqual(apps, set())
        self.assertFalse(code)

    def test_shared_file_runs_everything(self) -> None:
        for path in ("sdk/hng_app.h", "scripts/build_repository.py", ".github/workflows/release.yml", "other.txt"):
            with self.subTest(path=path):
                self._git("reset", "--hard", "-q", self.base)
                self._commit(path, "changed\n")
                with self.assertRaises(cp.Everything):
                    cp.select(self.base)

    def test_deleted_plugin_runs_everything(self) -> None:
        self._git("rm", "-q", "-r", "themes/aurora")
        self._git("commit", "-q", "-m", "remove aurora")
        with self.assertRaises(cp.Everything):
            cp.select(self.base)

    def test_base_commit_pr_merge(self) -> None:
        self._git("checkout", "-q", "-b", "feat")
        self._commit("themes/aurora/theme.json", '{"b": 2}', "feat")
        self._git("checkout", "-q", "main")
        self._commit("README.md", "main\n", "main")
        main_sha = self._git("rev-parse", "HEAD").strip()
        self._git("merge", "-q", "--no-ff", "feat", "-m", "merge feat")
        self.assertEqual(cp.base_commit({"GITHUB_EVENT_NAME": "pull_request"}), main_sha)

    def test_base_commit_dispatch_raises(self) -> None:
        with self.assertRaises(cp.Everything):
            cp.base_commit({"GITHUB_EVENT_NAME": "workflow_dispatch", "GITHUB_REF": "refs/heads/main"})

    def test_base_commit_main_uses_gh(self) -> None:
        sha = "a" * 40
        fake = subprocess.CompletedProcess([], 0, stdout=sha + "\n")
        with mock.patch.object(cp.subprocess, "run", return_value=fake) as m:
            got = cp.base_commit({
                "GITHUB_EVENT_NAME": "push",
                "GITHUB_REF": "refs/heads/main",
                "GITHUB_REPOSITORY": "Harmony-NG/harmony-ng-remote-plugins",
            })
        self.assertEqual(got, sha)
        m.assert_called_once()


if __name__ == "__main__":
    unittest.main()
