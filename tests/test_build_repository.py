"""Checks of scripts/build_repository.py: manifests, packages and repository.json.

    python3 -m unittest discover -s tests
"""
import hashlib
import io
import json
import pathlib
import sys
import tarfile
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import build_repository as br  # noqa: E402


def theme(folder: pathlib.Path, **extra) -> pathlib.Path:
    folder.mkdir(parents=True)
    meta = {"target": "remote", "type": "theme", "api": 1, "id": folder.name, "name": "T",
            "version": "1.2.3", "theme_api": 1, **extra}
    (folder / "manifest.json").write_text(json.dumps(meta))
    (folder / "theme.json").write_text("{}")
    return folder


class Repo(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.tmp.name)
        self.saved = br.ROOT
        br.ROOT = self.root

    def tearDown(self) -> None:
        br.ROOT = self.saved
        self.tmp.cleanup()

    def test_package_layout(self) -> None:
        folder = theme(self.root / "themes" / "neon")
        (folder / "build.sh").write_text("#!/bin/sh\n")
        (folder / "README.md").write_text("x")
        (folder / ".hidden").write_text("x")
        (folder / "src").mkdir()
        data = br.pack(folder)
        with tarfile.open(fileobj=io.BytesIO(data)) as tar:
            names = tar.getnames()
            self.assertEqual(names[0], "manifest.json", "manifest.json comes first")
            self.assertEqual(sorted(names), ["manifest.json", "theme.json"], "no script, readme, source or hidden file")
            self.assertTrue(all(m.uid == 0 and m.mtime == 0 for m in tar.getmembers()))
        self.assertEqual(data, br.pack(folder), "the same files give the same bytes")

    def test_app_program_mode_and_must_be_built(self) -> None:
        folder = self.root / "apps" / "game"
        folder.mkdir(parents=True)
        (folder / "manifest.json").write_text(json.dumps({
            "target": "remote", "type": "app", "api": 1, "id": "game", "name": "G", "version": "1.0.0",
            "entrypoint": "bin/game"}))
        with self.assertRaises(SystemExit):
            br.pack(folder)
        (folder / "bin").mkdir()
        (folder / "bin" / "game").write_bytes(b"\x7fELF")
        with tarfile.open(fileobj=io.BytesIO(br.pack(folder))) as tar:
            self.assertEqual(tar.getmember("bin/game").mode, 0o755)
            self.assertEqual(tar.getmember("manifest.json").mode, 0o644)

    def test_manifest_checks(self) -> None:
        theme(self.root / "themes" / "ok")
        self.assertEqual([m["id"] for _, m in br.plugins()], ["ok"])
        for bad in ({"bundled": True}, {"version": "1.2"}, {"version": "1.2.256"}, {"target": "hub"},
                    {"id": "other"}, {"type": "app"}):
            with self.subTest(bad=bad):
                folder = theme(self.root / "themes" / "bad", **bad)
                with self.assertRaises(SystemExit):
                    br.plugins()
                for f in folder.iterdir():
                    f.unlink()
                folder.rmdir()
        (self.root / "themes" / "Bad_Id").mkdir()
        (self.root / "themes" / "Bad_Id" / "manifest.json").write_text(json.dumps(
            {"target": "remote", "type": "theme", "id": "Bad_Id", "version": "1.0.0"}))
        with self.assertRaises(SystemExit):
            br.plugins()

    def test_too_large(self) -> None:
        folder = theme(self.root / "themes" / "big")
        import os
        (folder / "noise.png").write_bytes(os.urandom(br.MAX_BYTES + 10))
        with self.assertRaises(SystemExit):
            br.pack(folder)

    def test_index_names_the_hub_plugins_an_app_asks(self) -> None:
        folder = self.root / "apps" / "music"
        (folder / "bin").mkdir(parents=True)
        (folder / "bin" / "music").write_bytes(b"\x7fELF")
        (folder / "manifest.json").write_text(json.dumps({
            "target": "remote", "type": "app", "api": 1, "id": "music", "name": "M", "version": "1.0.0",
            "entrypoint": "bin/music", "permissions": ["plugin.call"], "plugins": ["roon"]}))
        dist = self.root / "dist"
        dist.mkdir()
        br.cmd_pack(dist)
        br.cmd_index(dist, "https://example.invalid/releases/download/")
        entry = json.loads((self.root / "repository.json").read_text())["plugins"][0]
        self.assertEqual((entry["permissions"], entry["plugins"]), (["plugin.call"], ["roon"]))

    def test_pack_subset(self) -> None:
        theme(self.root / "themes" / "one")
        theme(self.root / "themes" / "two")
        dist = self.root / "dist"
        br.cmd_pack(dist, {"one"})
        self.assertEqual([p.name for p in sorted(dist.iterdir())], ["one-1.2.3.tar.gz"])
        br.cmd_pack(dist, set())
        self.assertEqual([p.name for p in sorted(dist.iterdir())], ["one-1.2.3.tar.gz"])

    def test_index(self) -> None:
        folder = theme(self.root / "themes" / "neon", description="Bright")
        (folder / "preview.png").write_bytes(b"png")
        theme(self.root / "themes" / "unreleased")
        dist = self.root / "released"
        dist.mkdir()
        data = br.pack(folder)
        (dist / "neon-1.2.3.tar.gz").write_bytes(data)
        br.cmd_index(dist, "https://example.invalid/releases/download/")
        repo = json.loads((self.root / "repository.json").read_text())
        self.assertEqual(repo["catalog"], "remote-plugins")
        self.assertEqual(len(repo["plugins"]), 1, "a plugin without its released package is left out")
        e = repo["plugins"][0]
        self.assertEqual(e["url"], "https://example.invalid/releases/download/neon-v1.2.3/neon-1.2.3.tar.gz")
        self.assertEqual(e["sha256"], hashlib.sha256(data).hexdigest())
        self.assertEqual(e["size"], len(data))
        self.assertEqual(e["description"], "Bright")
        self.assertTrue(e["preview"].endswith("/themes/neon/preview.png"))
        self.assertNotIn("target", e)


class ThisRepository(unittest.TestCase):
    def test_every_plugin_is_valid(self) -> None:
        ids = [m["id"] for _, m in br.plugins()]
        self.assertEqual(len(ids), len(set(ids)), "ids are unique")
        for folder, meta in br.plugins():
            with self.subTest(plugin=meta["id"]):
                self.assertNotIn("bundled", meta)
                if meta["type"] == "app":
                    self.assertTrue((folder / "build.sh").is_file(), "an app has a build.sh")


if __name__ == "__main__":
    unittest.main()
